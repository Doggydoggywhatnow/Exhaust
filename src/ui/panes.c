#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "exhaust_panes.h"

typedef struct GroupWidgets {
    ExId group; ExWidget *box, *strip, *content; ExWidget *hdr, *back, *fwd, *title, *read, *more;
    ExWidget *tabs, *plus, *chev;        /* the box the tab buttons scroll in (W2), the + button and the list chevron at the right end of the strip */
    unsigned long long fit_sig;          /* what the tab widths were last worked out from (0: never); the widgets are made again with every change of the layout, so it starts at 0 */
    int pending;                         /* some tab's text was left for a later frame (the work of one frame is limited) */
    char full[300];                      /* the whole title of the header: what is drawn of it is cut to the room (fit_title) */
} GroupWidgets;
/* What shaping a tab's title cost, kept for as long as the tab lives and its title and the text size stay the same: the width the title likes and the title cut to the two widths it was cut to last. Fitting a long title shapes it about seven times, so without this a tab switch (every widget is made again) cost 40 ms with 300 tabs. */
typedef struct TabFit {
    ExId tab;
    unsigned long long key;              /* the title and the text size this entry is for */
    float nat, nat_cap;                  /* the width the tab likes (the title cut at nat_cap, plus its padding), 0 unknown */
    char *captext;                       /* the title cut to nat_cap, less the padding */
    float avail;                         /* the width text was cut to, 0 none */
    char *text;
} TabFit;
/* What a pane's tab strip keeps across the rebuilds of its widgets (W2): where it is scrolled and which tab is to be brought into view. */
typedef struct StripMem {
    ExId group;
    float scroll_x;                      /* the tab box's scroll, in pixels */
    float last_w;                        /* its width at the last layout: the widths of the tabs can be worked out when the widgets are new and have none */
    ExId seen_active, seen_focus;        /* the active tab and the tab with the keyboard focus the last time; a change brings that tab into view */
    size_t seen_n;
    ExId reveal;                         /* a tab to bring into view once the layout has put it somewhere (0: none) */
} StripMem;
#define EX_STRIP_MEM 16
typedef struct Cached { ExId tab; ExWidget *w; unsigned long epoch; } Cached;     /* epoch: the workspace's, when the content was made */

typedef struct Drag {
    int active;                  /* a tab is held down */
    int moving;                  /* moved far enough to be a drag */
    ExId tab;
    float x0, y0;
    ExId over;                   /* the pane highlighted as the drop target */
} Drag;

typedef struct Divider { int active; ExId split; size_t index; } Divider;

struct ExPanes {
    ExUi *ui;
    ExWorkspace *ws;
    ExId window;                 /* the workspace window these panes show; 0: the main window (and the right sidebar's group) */
    struct ExPanes *sibling[8]; size_t nsibling;   /* the panes of the other windows, for finding a tab's content (7g) */
    ExPanesHooks hooks;
    void *user;
    ExWidget *root;
    ExWidget *side_root;         /* the right sidebar's group of tabs (5e) */
    GroupWidgets *groups; size_t ngroups, capgroups;
    Cached *cache; size_t ncache, capcache;
    unsigned long built_layout;
    int header_visible;          /* the pane header strip is shown (5d) */
    int building_side;           /* the group being built is the right sidebar's (5e): its tabs are narrower */
    ExId shown_active;           /* the active group the highlighting was last set for */
    TabFit *fits; size_t nfits, capfits; TabFit scratch;          /* by tab id, in order; scratch stands in when memory is short */
    StripMem strips[EX_STRIP_MEM]; size_t nstrips, next_strip;     /* the strips of the groups seen (W2); the oldest is replaced when more than 16 groups come and go */
    Drag drag;
    Divider div;
};

static char *dup_str(const char *s) { size_t n = strlen(s); char *p = malloc(n + 1); if (p) memcpy(p, s, n + 1); return p; }

void ex_panes_tab_title(const ExTab *tab, char *out, size_t cap) {
    const char *base = tab->path, *slash, *dot;
    size_t n;
    if (!base || !base[0]) {
        snprintf(out, cap, "%s", strcmp(tab->view, "graph") == 0 ? "Graph" : strcmp(tab->view, "localgraph") == 0 ? "Local graph" : strcmp(tab->view, "canvas") == 0 ? "Canvas" : strcmp(tab->view, "settings") == 0 ? "Settings" : "New tab");
        return;
    }
    slash = strrchr(base, '/');
    if (slash) base = slash + 1;
    n = strlen(base);
    dot = strrchr(base, '.');
    if (dot && dot != base && (strcmp(dot, ".md") == 0 || strcmp(dot, ".markdown") == 0)) n = (size_t)(dot - base);
    snprintf(out, cap, "%.*s", (int)(n < cap ? n : cap - 1), base);
}

static GroupWidgets *group_widgets(ExPanes *p, ExId g) {
    size_t i;
    for (i = 0; i < p->ngroups; i++) if (p->groups[i].group == g) return &p->groups[i];
    return NULL;
}

static Cached *cached(ExPanes *p, ExId tab) {
    size_t i;
    for (i = 0; i < p->ncache; i++) if (p->cache[i].tab == tab) return &p->cache[i];
    return NULL;
}

void ex_panes_replace_content(ExPanes *p, ExId tab, ExWidget *content) {
    Cached *c = cached(p, tab);
    if (!c && content) {                                         /* the tab may be shown in another window */
        size_t i;
        for (i = 0; i < p->nsibling; i++) if (cached(p->sibling[i], tab)) { ex_panes_replace_content(p->sibling[i], tab, content); return; }
    }
    if (!c || !content) { ex_widget_free(content); return; }
    ex_ui_release(p->ui, c->w);
    if (c->w->parent) ex_widget_remove(c->w->parent, c->w);
    ex_widget_free(c->w);
    c->w = content;
    p->built_layout = (unsigned long)-1;                       /* the next update puts the new widget in place */
}

ExWidget *ex_panes_content(ExPanes *p, ExId tab) {
    Cached *c = cached(p, tab);
    size_t i;
    if (c) return c->w;
    for (i = 0; i < p->nsibling; i++) { Cached *s = cached(p->sibling[i], tab); if (s) return s->w; }
    return NULL;
}

void ex_panes_link(ExPanes *p, ExPanes *other, int link) {
    size_t i;
    if (!p || !other || p == other) return;
    for (i = 0; i < p->nsibling; i++) if (p->sibling[i] == other) { if (!link) p->sibling[i] = p->sibling[--p->nsibling]; return; }
    if (link && p->nsibling < 8) p->sibling[p->nsibling++] = other;
}

ExUi *ex_panes_ui(ExPanes *p) { return p ? p->ui : NULL; }

static int within(const ExWidget *w, float x, float y) { return w && x >= w->x && y >= w->y && x < w->x + w->w && y < w->y + w->h; }

ExId ex_panes_group_at(ExPanes *p, float x, float y) {
    size_t i;
    for (i = 0; i < p->ngroups; i++) if (within(p->groups[i].box, x, y)) return p->groups[i].group;
    return 0;
}

/* ---- input ---- */

static int in_chain(const ExWidget *root, const ExWidget *w) { for (; w; w = w->parent) if (w == root) return 1; return 0; }

static GroupWidgets *group_of_widget(ExPanes *p, const ExWidget *w) {
    size_t i;
    for (i = 0; i < p->ngroups; i++) if (in_chain(p->groups[i].box, w)) return &p->groups[i];
    return NULL;
}

static void set_drop_highlight(ExPanes *p, ExId group) {
    size_t i;
    for (i = 0; i < p->ngroups; i++) p->groups[i].box->border_token = p->groups[i].group == group ? EX_COLOR_ACCENT : EX_COLOR_BORDER;
    p->drag.over = group;
}

/* 0 middle, 1 left, 2 right, 3 above, 4 below: which part of a pane's content a point is in. */
static int zone_of(const ExWidget *c, float x, float y) {
    float fx = (x - c->x) / (c->w > 0 ? c->w : 1), fy = (y - c->y) / (c->h > 0 ? c->h : 1);
    if (fx < 0.25f && fx <= fy && fx <= 1 - fy) return 1;
    if (fx > 0.75f && 1 - fx <= fy && 1 - fx <= 1 - fy) return 2;
    if (fy < 0.25f) return 3;
    if (fy > 0.75f) return 4;
    return 0;
}

static int tab_mouse(ExWidget *w, ExMouse kind, float x, float y, ExWidget *under, void *user) {
    ExPanes *p = user;
    ExRenderer *r = ex_ui_renderer(p->ui);
    if (kind == EX_MOUSE_DOWN) {
        p->drag.active = 1; p->drag.moving = 0; p->drag.tab = w->tag; p->drag.x0 = x; p->drag.y0 = y; p->drag.over = 0;
        return 1;
    }
    if (!p->drag.active) return 1;
    if (kind == EX_MOUSE_DRAG) {
        if (!p->drag.moving && (fabsf(x - p->drag.x0) > (float)ex_px(r, 6) || fabsf(y - p->drag.y0) > (float)ex_px(r, 6))) p->drag.moving = 1;
        if (p->drag.moving) {
            GroupWidgets *gw = group_of_widget(p, under);
            set_drop_highlight(p, gw ? gw->group : 0);
        }
        return 1;
    }
    /* released */
    p->drag.active = 0;
    set_drop_highlight(p, 0);
    if (!p->drag.moving) {                                       /* a click: show the tab */
        ex_ws_activate(p->ws, w->tag);
        if (p->hooks.tab_shown) p->hooks.tab_shown(p, w->tag, p->user);
        return 1;
    }
    p->drag.moving = 0;
    {
        GroupWidgets *gw = group_of_widget(p, under);
        ExId tab = p->drag.tab;
        if (!gw) {                                                /* outside every pane */
            if (p->hooks.popout && (x < p->root->x || y < p->root->y || x >= p->root->x + p->root->w || y >= p->root->y + p->root->h)) p->hooks.popout(p, tab, p->user);
            return 1;
        }
        if (in_chain(gw->strip, under)) {                         /* on a tab strip: before the first tab whose middle is to the right */
            size_t idx = 0;
            ExWidget *c;
            for (c = (gw->tabs ? gw->tabs : gw->strip)->first_child; c; c = c->next) {        /* every tab, also the ones scrolled out of sight (their places are where the layout put them) */
                if (c->tag == 0 || c->type != EX_WIDGET_BUTTON || c->on_mouse != tab_mouse) continue;
                if (c->x + c->w / 2 < x) idx++;
            }
            if (ex_ws_tab(p->ws, tab)->group == gw->group) {      /* moving inside a group: the tab itself is not counted */
                size_t k, before = 0;
                for (k = 0; k < idx && k < ex_ws_group_tab_count(p->ws, gw->group); k++) if (ex_ws_group_tab(p->ws, gw->group, k) == tab) before = 1;
                idx -= before;
            }
            ex_ws_move_tab(p->ws, tab, gw->group, idx);
        } else {
            switch (zone_of(gw->content, x, y)) {
            case 1: ex_ws_split(p->ws, gw->group, EX_SPLIT_HORIZONTAL, 0, tab); break;
            case 2: ex_ws_split(p->ws, gw->group, EX_SPLIT_HORIZONTAL, 1, tab); break;
            case 3: ex_ws_split(p->ws, gw->group, EX_SPLIT_VERTICAL, 0, tab); break;
            case 4: ex_ws_split(p->ws, gw->group, EX_SPLIT_VERTICAL, 1, tab); break;
            default: ex_ws_move_tab(p->ws, tab, gw->group, (size_t)-1); break;
            }
        }
    }
    return 1;
}

ExId ex_panes_tab_of_widget(ExPanes *p, const ExWidget *w) {
    (void)p;
    for (; w; w = w->parent) if (w->on_mouse == tab_mouse && w->type == EX_WIDGET_BUTTON) return w->tag;
    return 0;
}

static void close_click(ExWidget *w, void *user) {
    ExPanes *p = user;
    if (p->hooks.close_tab && !p->hooks.close_tab(p, w->tag, p->user)) return;
    ex_ws_close_tab(p->ws, w->tag);
}

/* ---- the pane header (5d) ---- */

static void set_name(ExWidget *w, const char *name);

static void back_click(ExWidget *w, void *user) { ExPanes *p = user; if (p->hooks.navigate) p->hooks.navigate(p, w->tag, -1, p->user); }
static void fwd_click(ExWidget *w, void *user) { ExPanes *p = user; if (p->hooks.navigate) p->hooks.navigate(p, w->tag, 1, p->user); }
static void read_click(ExWidget *w, void *user) { ExPanes *p = user; if (p->hooks.toggle_reading) p->hooks.toggle_reading(p, w->tag, p->user); }
static void more_click(ExWidget *w, void *user) { ExPanes *p = user; if (p->hooks.pane_menu) p->hooks.pane_menu(p, w->tag, w->x, w->y + w->h, p->user); }

static ExWidget *header_button(ExPanes *p, ExId g, const char *name, int icon, ExClickFn fn) {
    ExWidget *b = ex_widget_button(p->ui, name, fn, p);
    if (!b) return NULL;
    ex_widget_set_icon(b, icon);
    b->tag = g; b->bg_token = EX_COLOR_BACKGROUND; b->border_token = -1;
    b->width = ex_size_token(EX_SIZE_SPACING, 3.0f); b->height = ex_size_token(EX_SIZE_SPACING, 3.0f);
    return b;
}

/* What is drawn of the title is cut to the room the header has *now* (an ellipsis), from the whole title kept as the accessible name. Called by sync_headers, and once a frame by the
 * title's own tick, which runs after the layout and before the draw: the title is right on the first frame and in the frame of a resize (ISSUES 40). */
static void fit_title(ExPanes *p, GroupWidgets *gw) {
    const char *title = gw->full;
    char shown[320] = "";
    float sp = (float)ex_theme_size(ex_ui_theme(p->ui), EX_SIZE_SPACING) * ex_renderer_scale(ex_ui_renderer(p->ui));
    float room = gw->hdr->w - (gw->back->w + gw->fwd->w + (gw->read->hidden ? 0.0f : gw->read->w) + gw->more->w) - 6.0f * 0.25f * sp - 2.0f * 0.5f * sp;   /* the strip less its buttons, gaps and padding */
    if (room > 8.0f && title[0]) {                                                  /* until a layout has given the room, the title waits */
        size_t fl = ex_text_fit(ex_ui_renderer(p->ui), ex_ui_font(p->ui, gw->title->font_token, 0), ex_ui_base_size(p->ui), title, strlen(title), room, shown, sizeof shown);
        shown[fl < sizeof shown ? fl : sizeof shown - 1] = 0;
    }
    if (!gw->title->text || strcmp(gw->title->text, shown)) ex_widget_set_text(gw->title, shown);
}

static void title_tick(ExWidget *w, void *user) {
    ExPanes *p = user;
    size_t i;
    for (i = 0; i < p->ngroups; i++) if (p->groups[i].title == w && p->groups[i].hdr && !p->groups[i].hdr->hidden) { fit_title(p, &p->groups[i]); return; }
}

/* Brings the headers up to date with the workspace: the title, whether back and forward have somewhere to go, the reading switch. */
static void sync_headers(ExPanes *p) {
    size_t i;
    for (i = 0; i < p->ngroups; i++) {
        GroupWidgets *gw = &p->groups[i];
        const ExTab *t = ex_ws_tab(p->ws, ex_ws_group_active(p->ws, gw->group));
        char title[300] = "";
        int full = t && t->view && !strcmp(t->view, "settings");                          /* the settings fill the pane: no tabs and no header (ISSUES 133) */
        if (gw->strip) gw->strip->hidden = full;
        if (!gw->hdr) continue;
        gw->hdr->hidden = full || !p->header_visible;
        if (t) ex_panes_tab_title(t, title, sizeof title);
        if (!gw->title->name || strcmp(gw->title->name, title[0] ? title : "No tab")) set_name(gw->title, title[0] ? title : "No tab");   /* the screen reader gets the whole title */
        snprintf(gw->full, sizeof gw->full, "%s", title);
        fit_title(p, gw);
        gw->back->disabled = !ex_ws_history_can(p->ws, gw->group, -1);
        gw->fwd->disabled = !ex_ws_history_can(p->ws, gw->group, 1);
        gw->read->hidden = !(t && t->view && !strcmp(t->view, "note"));
        gw->read->selected = t && t->mode && !strcmp(t->mode, "reading");
        gw->read->disabled = 0;
    }
}

void ex_panes_set_header_visible(ExPanes *p, int visible) { p->header_visible = visible != 0; sync_headers(p); }
ExWidget *ex_panes_header(ExPanes *p, ExId group) { size_t i; for (i = 0; i < p->ngroups; i++) if (p->groups[i].group == group) return p->groups[i].hdr; return NULL; }
ExWidget *ex_panes_header_button(ExPanes *p, ExId group, const char *name) {
    size_t i;
    for (i = 0; i < p->ngroups; i++) if (p->groups[i].group == group) {
        const GroupWidgets *gw = &p->groups[i];
        ExWidget *b[4] = {gw->back, gw->fwd, gw->read, gw->more};
        size_t k;
        for (k = 0; k < 4; k++) if (b[k] && b[k]->name && !strcmp(b[k]->name, name)) return b[k];
    }
    return NULL;
}
const char *ex_panes_header_title(ExPanes *p, ExId group) { size_t i; for (i = 0; i < p->ngroups; i++) if (p->groups[i].group == group && p->groups[i].title) return p->groups[i].title->text; return NULL; }

static void new_click(ExWidget *w, void *user) {
    ExPanes *p = user;
    if (p->hooks.new_tab) p->hooks.new_tab(p, w->tag, p->user);
}

static void chev_click(ExWidget *w, void *user) {
    ExPanes *p = user;
    if (p->hooks.tab_list) p->hooks.tab_list(p, w->tag, w->x, w->y + w->h, p->user);
}

/* A press anywhere in a pane gives it the focus; the press itself is handled as usual. */
static int group_mouse(ExWidget *w, ExMouse kind, float x, float y, ExWidget *under, void *user) {
    ExPanes *p = user;
    (void)x; (void)y; (void)under;
    if (kind == EX_MOUSE_DOWN && ex_ws_active_group(p->ws) != w->tag) {
        ex_ws_set_active_group(p->ws, w->tag);
        if (p->hooks.tab_shown && ex_ws_group_active(p->ws, w->tag)) p->hooks.tab_shown(p, ex_ws_group_active(p->ws, w->tag), p->user);
    }
    return 0;
}

static void apply_ratios(ExPanes *p, ExWidget *split_w) {
    ExId s = split_w->tag;
    size_t i = 0;
    ExWidget *c;
    for (c = split_w->first_child; c && i < ex_ws_split_count(p->ws, s); c = c->next, i++) {
        if (ex_ws_split_dir(p->ws, s) == EX_SPLIT_HORIZONTAL) c->width = ex_size_percent(ex_ws_split_ratio(p->ws, s, i));
        else c->height = ex_size_percent(ex_ws_split_ratio(p->ws, s, i));
    }
}

static int split_mouse(ExWidget *w, ExMouse kind, float x, float y, ExWidget *under, void *user) {
    ExPanes *p = user;
    ExRenderer *r = ex_ui_renderer(p->ui);
    int horiz = ex_ws_split_dir(p->ws, w->tag) == EX_SPLIT_HORIZONTAL;
    (void)under;
    if (kind == EX_MOUSE_DOWN) {
        size_t i = 0;
        ExWidget *c;
        float reach = (float)ex_px(r, 4);
        for (c = w->first_child; c && c->next; c = c->next, i++) {
            float edge = horiz ? c->x + c->w : c->y + c->h, pos = horiz ? x : y;
            if (fabsf(pos - edge) <= reach) { p->div.active = 1; p->div.split = w->tag; p->div.index = i; return 1; }
        }
        return 0;
    }
    if (!p->div.active) return 1;
    if (kind == EX_MOUSE_DRAG) {
        ExWidget *c = w->first_child;
        size_t i;
        float extent = horiz ? w->w : w->h, start;
        for (i = 0; c && i < p->div.index; i++) c = c->next;
        if (!c || extent <= 0) return 1;
        start = horiz ? c->x : c->y;
        {   /* a pane keeps room for its tab strip: narrower than this the strip would spill over the next pane */
            float want = ((horiz ? x : y) - start) / extent;
            float min = (float)ex_px(r, 160) / extent, pair = ex_ws_split_ratio(p->ws, p->div.split, p->div.index) + ex_ws_split_ratio(p->ws, p->div.split, p->div.index + 1);
            if (min > pair / 2.0f) min = pair / 2.0f;
            if (want < min) want = min;
            if (want > pair - min) want = pair - min;
            ex_ws_set_ratio(p->ws, p->div.split, p->div.index, want);
        }
        apply_ratios(p, w);
    } else p->div.active = 0;
    return 1;
}

/* ---- drops from the desktop ---- */

static int group_drop(ExWidget *w, int is_file, const char *data, float x, float y, void *user) {
    ExPanes *p = user;
    ExId g = w->tag;
    GroupWidgets *gw = group_widgets(p, g);
    if (is_file) {
        if (p->hooks.drop_attach && gw && gw->content && gw->content->first_child) {
            ExWidget *c = gw->content->first_child;
            if (c->type == EX_WIDGET_EDITOR && c->editor && !ex_editor_readonly(c->editor) && within(c, x, y) && p->hooks.drop_attach(p, g, data, c, x, y, p->user)) {
                ex_ws_set_active_group(p->ws, g);
                return 1;
            }
        }
        return p->hooks.drop_file ? p->hooks.drop_file(p, g, data, p->user) : 0;
    }
    if (gw && gw->content && gw->content->first_child) {
        ExWidget *c = gw->content->first_child;
        if (c->type == EX_WIDGET_EDITOR && c->editor && !ex_editor_readonly(c->editor) && within(c, x, y)) {
            ex_editor_drop_text(c->editor, ex_ui_renderer(p->ui), x, y, data, strlen(data));
            ex_ws_set_active_group(p->ws, g);
            return 1;
        }
    }
    return 0;
}

/* ---- building ---- */

static void add_group(ExPanes *p, GroupWidgets gw) {
    if (p->ngroups == p->capgroups) {
        size_t nc = p->capgroups ? p->capgroups * 2 : 8;
        GroupWidgets *ng = realloc(p->groups, nc * sizeof *ng);
        if (!ng) return;
        p->groups = ng;
        p->capgroups = nc;
    }
    p->groups[p->ngroups++] = gw;
}

static void set_name(ExWidget *w, const char *name) { free(w->name); w->name = dup_str(name); }

/* What a tab's button says: its title, with a bullet in front of a pinned tab's until icons are drawn. */
static void tab_label(const ExTab *t, char *label, size_t cap) {
    char title[256];
    ex_panes_tab_title(t, title, sizeof title);
    snprintf(label, cap, "%s%s", t->pinned ? "\xE2\x80\xA2 " : "", title);
}

/* ---- the widths of the tabs and their scroll (W2, ISSUES 43) ---- */

static StripMem *strip_mem(ExPanes *p, ExId group) {
    size_t i;
    StripMem *m;
    for (i = 0; i < p->nstrips; i++) if (p->strips[i].group == group) return &p->strips[i];
    if (p->nstrips < EX_STRIP_MEM) m = &p->strips[p->nstrips++];
    else { m = &p->strips[p->next_strip]; p->next_strip = (p->next_strip + 1) % EX_STRIP_MEM; }
    memset(m, 0, sizeof *m);
    m->group = group;
    return m;
}

static unsigned long long fit_key(const ExPanes *p, const char *label, float size_px) {
    unsigned long long h = 1469598103934665603ULL;
    const unsigned char *c = (const unsigned char *)label;
    for (; *c; c++) { h ^= *c; h *= 1099511628211ULL; }
    h ^= (unsigned long long)(size_px * 16.0f) * 0x9E3779B97F4A7C15ULL;
    h ^= (unsigned long long)ex_fontlib_generation(ex_renderer_fonts(ex_ui_renderer(p->ui))) * 0xC2B2AE3D27D4EB4FULL;     /* a title cut for another font is cut again (W7) */
    return h ? h : 1;
}

static void fit_reset(TabFit *e) { free(e->captext); free(e->text); e->captext = e->text = NULL; e->nat = e->nat_cap = e->avail = 0.0f; }

/* The entry of a tab (made when there is none); an entry made for another title or size starts again. The pointer is good until the next entry is made. */
static TabFit *fit_get(ExPanes *p, ExId tab, unsigned long long key) {
    size_t lo = 0, hi = p->nfits;
    TabFit *e;
    while (lo < hi) { size_t mid = lo + (hi - lo) / 2; if (p->fits[mid].tab < tab) lo = mid + 1; else hi = mid; }
    if (lo < p->nfits && p->fits[lo].tab == tab) e = &p->fits[lo];
    else {
        if (p->nfits == p->capfits) {
            size_t nc = p->capfits ? p->capfits * 2 : 32;
            TabFit *nf = realloc(p->fits, nc * sizeof *nf);
            if (!nf) { fit_reset(&p->scratch); p->scratch.tab = tab; p->scratch.key = key; return &p->scratch; }
            p->fits = nf; p->capfits = nc;
        }
        memmove(&p->fits[lo + 1], &p->fits[lo], (p->nfits - lo) * sizeof *e);
        e = &p->fits[lo];
        memset(e, 0, sizeof *e);
        e->tab = tab;
        p->nfits++;
    }
    if (e->key != key) { fit_reset(e); e->key = key; }
    return e;
}

static void fit_prune(ExPanes *p) {                                   /* the entries of tabs that are gone */
    size_t i, k = 0;
    for (i = 0; i < p->nfits; i++) {
        if (ex_ws_tab(p->ws, p->fits[i].tab)) p->fits[k++] = p->fits[i];
        else fit_reset(&p->fits[i]);
    }
    p->nfits = k;
}

static void set_text_if(ExWidget *b, const char *text) { if (!b->text || strcmp(b->text, text)) ex_widget_set_text(b, text); }

/* The start of a title, with an ellipsis: what a tab says until its title has been cut to the room (no shaping). */
static void cheap_cut(const char *label, char *out, size_t cap, size_t keep) {
    size_t n = strlen(label);
    if (n <= keep) { snprintf(out, cap, "%s", label); return; }
    while (keep > 0 && ((unsigned char)label[keep] & 0xC0) == 0x80) keep--;
    if (keep + 4 > cap) keep = cap > 4 ? cap - 4 : 0;
    memcpy(out, label, keep);
    memcpy(out + keep, "\xE2\x80\xA6", 4);
}

/* A tab that is in or near the part of the strip that shows (by the last layout). */
static int tab_near_view(const ExWidget *tabs, const ExWidget *b) {
    return b->w > 0 && b->x + b->w > tabs->x - tabs->w * 0.5f && b->x < tabs->x + tabs->w * 1.5f;
}

#define EX_FIT_BUDGET 24      /* titles cut in one frame, besides the ones that show */

/* Gives each tab button its width and its text from the room the tab box has. A tab is as wide as its title up to 200 px at 100% (110 in the
 * sidebar). When they do not all fit the longest ones shrink to one width (a title that is short enough keeps its size) down to 80 px; below that the
 * box scrolls. Cutting a title shapes it, so what was worked out is kept (TabFit), and the titles that do not show are cut a few at a time, over
 * the next frames (the work of a frame does not depend on the number of tabs). Returns 1 if some tab was left for a later frame. */
static int fit_tabs(ExPanes *p, GroupWidgets *gw, float room) {
    ExWidget *tabs = gw->tabs, *c;
    ExRenderer *r = ex_ui_renderer(p->ui);
    float scale = ex_renderer_scale(r), sp = (float)ex_theme_size(ex_ui_theme(p->ui), EX_SIZE_SPACING) * scale, cap, minw, gap, cw, overhead, total = 0.0f, width, quantum, *nat;
    size_t n = 0, kids = 0, i, left = 0;
    int budget = EX_FIT_BUDGET, side = gw->group == ex_ws_side_group(p->ws, EX_SIDE_RIGHT);
    for (c = tabs->first_child; c; c = c->next) { kids++; if (c->on_mouse == tab_mouse) n++; }
    if (n == 0) return 0;
    nat = calloc(n, sizeof *nat);
    if (!nat) return 0;
    cap = (float)ex_px(r, side ? 110 : 200);
    minw = (float)ex_px(r, 80); if (minw > cap) minw = cap;
    quantum = (float)ex_px(r, 4);                                                       /* the common width moves in steps: a drag of the window does not cut every title at every pixel */
    gap = (float)lroundf(tabs->gap * sp);
    cw = (float)lroundf(2.0f * sp);                                                     /* a close button's width (build_group) */
    overhead = (float)(kids - 1) * gap + (float)(kids - n) * cw;                        /* the gaps between the buttons and the close buttons */
    i = 0;
    for (c = tabs->first_child; c; c = c->next) {                                       /* how wide each tab likes to be */
        const ExTab *t;
        TabFit *e;
        char label[300], fitted[340];
        float pad, size;
        size_t fl;
        if (c->on_mouse != tab_mouse) continue;
        t = ex_ws_tab(p->ws, c->tag);
        pad = (float)lroundf(c->pad_x * sp);
        size = ex_ui_base_size(p->ui) * c->text_scale;
        if (t) {
            tab_label(t, label, sizeof label);
            e = fit_get(p, c->tag, fit_key(p, label, size * scale));
            if (e->nat > 0.0f && e->nat_cap == cap && e->captext) nat[i] = e->nat;
            else if (budget > 0 || tab_near_view(tabs, c)) {
                ExFont *font = ex_ui_font(p->ui, c->font_token, c->bold);
                if (budget > 0) budget--;
                fl = ex_text_fit(r, font, size, label, strlen(label), cap - 2.0f * pad, fitted, sizeof fitted);
                fitted[fl < sizeof fitted ? fl : sizeof fitted - 1] = 0;
                free(e->captext);
                e->captext = malloc(strlen(fitted) + 1);
                if (e->captext) { strcpy(e->captext, fitted); e->nat = ex_text_measure(r, font, size, fitted, strlen(fitted)) + 2.0f * pad; e->nat_cap = cap; nat[i] = e->nat; }
                else nat[i] = cap;
            } else { nat[i] = cap; left++; }                                            /* not known yet: it is taken to want the most */
        }
        if (nat[i] > cap) nat[i] = cap;
        total += nat[i];
        i++;
    }
    if (total + overhead <= room) memset(&tabs->width, 0, sizeof tabs->width);          /* they fit: the box is as wide as they are (fit), so the + and the chevron follow the last tab */
    else tabs->width = ex_size_grow();                                                  /* else it takes the room, and they sit at the right end of the strip */
    width = cap;
    if (total + overhead > room) {                                                      /* they do not all fit: one width for the long ones */
        float lo = minw, hi = cap, need = overhead;
        for (i = 0; i < n; i++) need += nat[i] < lo ? nat[i] : lo;
        if (need >= room) width = minw;                                                 /* not even at the least width: the box scrolls */
        else {
            int k;
            for (k = 0; k < 24; k++) {
                float mid = (lo + hi) / 2.0f, f = overhead;
                for (i = 0; i < n; i++) f += nat[i] < mid ? nat[i] : mid;
                if (f <= room) lo = mid; else hi = mid;
            }
            width = floorf(lo / quantum) * quantum;
            if (width < minw) width = minw;
        }
    }
    i = 0;
    for (c = tabs->first_child; c; c = c->next) {
        const ExTab *t;
        TabFit *e;
        char label[300], fitted[340];
        float pad, size, avail;
        size_t fl;
        if (c->on_mouse != tab_mouse) continue;
        t = ex_ws_tab(p->ws, c->tag);
        pad = (float)lroundf(c->pad_x * sp);
        size = ex_ui_base_size(p->ui) * c->text_scale;
        e = NULL;
        if (t) { tab_label(t, label, sizeof label); e = fit_get(p, c->tag, fit_key(p, label, size * scale)); }
        if (nat[i] <= width + 0.5f) {                                                   /* as wide as its title */
            memset(&c->width, 0, sizeof c->width);
            if (e && e->captext && e->nat_cap == cap) set_text_if(c, e->captext);
            else if (e) left++;
        } else {                                                                        /* the common width, the title cut to it */
            c->width = ex_size_px(p->ui, floorf(width) / (scale > 0 ? scale : 1.0f));
            avail = floorf(width) - 2.0f * pad;
            if (e && e->text && e->avail == avail) set_text_if(c, e->text);
            else if (e && (budget > 0 || tab_near_view(tabs, c))) {
                ExFont *font = ex_ui_font(p->ui, c->font_token, c->bold);
                if (budget > 0) budget--;
                fl = ex_text_fit(r, font, size, label, strlen(label), avail, fitted, sizeof fitted);
                fitted[fl < sizeof fitted ? fl : sizeof fitted - 1] = 0;
                free(e->text);
                e->text = malloc(strlen(fitted) + 1);
                if (e->text) { strcpy(e->text, fitted); e->avail = avail; set_text_if(c, e->text); }
            } else if (e) left++;
        }
        i++;
    }
    free(nat);
    return left > 0;
}

/* Brings the tab strip of a group up to date: the widths and texts of its tabs when the room, the number of tabs or the scale changed (or work was left), and
 * a tab into view when one has to be. Called every frame before the layout. */
static void sync_strip(ExPanes *p, GroupWidgets *gw) {
    ExWidget *tabs = gw->tabs, *c;
    ExRenderer *r = ex_ui_renderer(p->ui);
    StripMem *m;
    float scale = ex_renderer_scale(r), room;
    unsigned long long sig;
    size_t n = 0;
    ExId active;
    int side;
    if (!tabs) return;
    m = strip_mem(p, gw->group);
    for (c = tabs->first_child; c; c = c->next) if (c->on_mouse == tab_mouse) n++;
    active = ex_ws_group_active(p->ws, gw->group);
    if (m->seen_active != active || m->seen_n != n) { m->reveal = active; m->seen_active = active; m->seen_n = n; }      /* a click, a command, a tab opened or closed */
    {
        ExWidget *f = ex_ui_focus(p->ui);
        ExId ft = f && f->parent == tabs ? f->tag : 0;
        if (ft && ft != m->seen_focus) m->reveal = ft;                                                                  /* the keyboard moved to a tab */
        m->seen_focus = ft;
    }
    if (gw->chev) gw->chev->hidden = n < 2;                                                                             /* a list of one tab is no use */
    if (gw->strip->w > 0) {                                                                                             /* the room for the tabs: the strip less the + and the chevron (not the tab box: that is as wide as its tabs when they fit) */
        float sp = (float)ex_theme_size(ex_ui_theme(p->ui), EX_SIZE_SPACING) * scale, gap = (float)lroundf(gw->strip->gap * sp);
        float avail = gw->strip->w - 2.0f * (float)lroundf(gw->strip->pad_x * sp);
        if (gw->plus) avail -= (gw->plus->w > 0 ? gw->plus->w : 3.0f * sp) + gap;
        if (gw->chev && !gw->chev->hidden) avail -= (gw->chev->w > 0 ? gw->chev->w : 2.5f * sp) + gap;
        m->last_w = avail > 0.0f ? avail : 0.0f;
    }
    room = m->last_w;
    if (n == 0) { memset(&tabs->width, 0, sizeof tabs->width); m->scroll_x = tabs->scroll_x; return; }     /* no tab: the + is at the start */
    if (room < 1.0f) { if (tabs->w > 0 || gw->strip->w > 0) tabs->width = ex_size_grow(); m->scroll_x = tabs->scroll_x; return; }   /* no room: the box takes what there is (a pane can shrink to nothing) */
    side = gw->group == ex_ws_side_group(p->ws, EX_SIDE_RIGHT);
    sig = ((unsigned long long)lroundf(room) << 24) ^ ((unsigned long long)n << 8) ^ ((unsigned long long)(scale * 100.0f) << 1) ^ (unsigned long long)side ^ (1ULL << 62);
    if (sig != gw->fit_sig || gw->pending) {
        gw->pending = fit_tabs(p, gw, room);
        if (gw->pending) ex_ui_request_frame();                                                                         /* more titles to cut: another frame, even if nothing else happens */
        gw->fit_sig = sig;
        m->scroll_x = tabs->scroll_x;
        return;                                                                                                         /* the places of the tabs are from before: the layout comes next */
    }
    if (tabs->w > 0 && tabs->last_child && tabs->last_child->w > 0) {                                                   /* laid out with these widths */
        if (m->reveal) {
            ExWidget *b = NULL, *x = NULL;
            for (c = tabs->first_child; c; c = c->next) {
                if (c->on_mouse == tab_mouse && c->tag == m->reveal) { b = c; x = c->next && c->next->on_click == close_click && c->next->tag == c->tag ? c->next : NULL; break; }
            }
            if (b && b->w > 0) {
                float left = b->x, right = (x ? x->x + x->w : b->x + b->w), edge = tabs->x + tabs->w;
                if (left < tabs->x) ex_ui_hscroll(p->ui, tabs, left - tabs->x);
                else if (right > edge) ex_ui_hscroll(p->ui, tabs, right - edge);
                m->reveal = 0;
            } else if (!b) m->reveal = 0;                                                                              /* gone */
        }
        if (tabs->scroll_x > ex_ui_hscroll_max(tabs)) tabs->scroll_x = ex_ui_hscroll_max(tabs);                         /* fewer or narrower tabs: no empty room at the end */
    }
    m->scroll_x = tabs->scroll_x;                                                                                       /* the wheel moved it, or this did */
}

static void sync_strips(ExPanes *p) { size_t i; for (i = 0; i < p->ngroups; i++) sync_strip(p, &p->groups[i]); }

static ExWidget *build_tab_button(ExPanes *p, const ExTab *t, int active_tab, int active_group) {
    char title[256], label[300], name[320];
    ExWidget *b;
    ex_panes_tab_title(t, title, sizeof title);
    tab_label(t, label, sizeof label);
    b = ex_widget_button(p->ui, label, NULL, NULL);
    if (!b) return NULL;
    {   /* what the tab says until its strip has been sized (sync_strip): what was cut before, or the start of the title */
        ExRenderer *r = ex_ui_renderer(p->ui);
        TabFit *e = fit_get(p, t->id, fit_key(p, label, ex_ui_base_size(p->ui) * b->text_scale * ex_renderer_scale(r)));
        char cheap[64];
        if (e->text) ex_widget_set_text(b, e->text);
        else if (e->captext) ex_widget_set_text(b, e->captext);
        else { cheap_cut(label, cheap, sizeof cheap, 8); ex_widget_set_text(b, cheap); }
    }
    snprintf(name, sizeof name, "Tab: %s%s%s", title, t->pinned ? " (pinned)" : "", t->stacked ? " (stacked)" : "");
    set_name(b, name);
    ex_widget_set_full(b, label);                         /* a title cut to the strip's room says itself when the pointer rests on it (ISSUES 115 a) */
    b->bg_token = EX_COLOR_BACKGROUND_ALT;
    b->border_token = -1;
    b->pad_x = 1.0f;
    b->pad_y = 0.5f;
    b->selected = active_tab;
    b->text_token = active_tab && active_group ? EX_COLOR_TEXT : EX_COLOR_TEXT_MUTED;
    b->tag = t->id;
    b->on_mouse = tab_mouse;
    b->on_mouse_user = p;
    return b;
}

static ExWidget *build_group(ExPanes *p, ExId g) {
    ExWidget *box = ex_widget_box(p->ui, 1, "Pane"), *strip = ex_widget_box(p->ui, 0, "Tabs"), *content = ex_widget_box(p->ui, 1, "Content");
    ExWidget *hdr = ex_widget_box(p->ui, 0, "Pane header");
    ExWidget *tabs = ex_widget_box(p->ui, 0, "Open tabs"), *plus = NULL, *chev = NULL;
    size_t i, n = ex_ws_group_tab_count(p->ws, g);
    int active_group = ex_ws_active_group(p->ws) == g;
    GroupWidgets gw;
    ExId active = ex_ws_group_active(p->ws, g);
    if (!box || !strip || !content || !tabs) return box;
    box->tag = g; box->width = ex_size_grow(); box->height = ex_size_grow();
    box->bg_token = EX_COLOR_BACKGROUND; box->border_token = EX_COLOR_BORDER;   /* not clipped itself: Clay lets the children of a clipped box grow to the size of their contents, so the pane could not shrink (GitHub issue 2); the tab strip and the content are clipped instead */
    box->on_mouse = group_mouse; box->on_mouse_user = p;
    box->on_drop = group_drop; box->on_drop_user = p;
    strip->tag = g; strip->width = ex_size_grow(); strip->height = ex_size_token(EX_SIZE_TAB_HEIGHT, 1.0f);
    strip->bg_token = EX_COLOR_BACKGROUND_ALT; strip->pad_x = 0.5f; strip->gap = 0.25f;     /* not clipped: its tab box is, which can shrink (W2) */
    tabs->tag = g; tabs->width = ex_size_grow(); tabs->height = ex_size_grow(); tabs->gap = 0.25f;
    tabs->clip = 1; tabs->hscroll = 1; tabs->scroll_x = strip_mem(p, g)->scroll_x;          /* the tabs scroll sideways when they do not fit; the scroll is kept across rebuilds */
    content->tag = g; content->width = ex_size_grow(); content->height = ex_size_grow(); content->clip = 1;
    for (i = 0; i < n; i++) {
        const ExTab *t = ex_ws_tab(p->ws, ex_ws_group_tab(p->ws, g, i));
        ExWidget *b;
        if (!t) continue;
        b = build_tab_button(p, t, t->id == active, active_group);
        if (b) ex_widget_add(tabs, b);
        if (b && !t->pinned) {
            char cn[320];
            ExWidget *x = ex_widget_button(p->ui, "\xC3\x97", close_click, p);
            if (!x) continue;
            snprintf(cn, sizeof cn, "Close %s", b->name + 5);
            set_name(x, cn);
            x->tag = t->id; x->bg_token = EX_COLOR_BACKGROUND_ALT; x->border_token = -1; x->pad_x = 0.0f; x->pad_y = 0.5f;
            x->width = ex_size_token(EX_SIZE_SPACING, 2.0f);                    /* a known width: the tabs' widths are worked out from it (sync_strip) */
            x->text_token = EX_COLOR_TEXT_MUTED;
            x->tooltip = 1;                                                     /* "Close <tab>" below the pointer (ISSUES 115 a) */
            ex_widget_add(tabs, x);
        }
    }
    ex_widget_add(strip, tabs);
    if (p->hooks.new_tab) {
        plus = ex_widget_button(p->ui, "+", new_click, p);
        if (plus) {
            set_name(plus, "New tab");
            plus->tooltip = 1;
            plus->tag = g; plus->bg_token = EX_COLOR_BACKGROUND_ALT; plus->border_token = -1; plus->pad_x = 1.0f; plus->pad_y = 0.5f;
            plus->height = ex_size_token(EX_SIZE_SPACING, 3.6f);                      /* as tall as a tab */
            ex_widget_add(strip, plus);
        }
    }
    if (p->hooks.tab_list) {                                                  /* the list of every tab: the way to one that is scrolled out of sight (W2) */
        chev = ex_widget_button(p->ui, "", chev_click, p);
        if (chev) {
            ex_widget_set_icon(chev, EX_ICON_CHEVRON_DOWN);
            set_name(chev, "Show open tabs");
            chev->tag = g; chev->bg_token = EX_COLOR_BACKGROUND_ALT; chev->border_token = -1;
            chev->width = ex_size_token(EX_SIZE_SPACING, 2.5f); chev->height = ex_size_token(EX_SIZE_SPACING, 3.6f);
            ex_widget_add(strip, chev);
        }
    }
    if (active) {
        Cached *c = cached(p, active);
        if (!c && p->hooks.make_content) {
            const ExTab *t = ex_ws_tab(p->ws, active);
            ExWidget *w = t ? p->hooks.make_content(p, t, p->user) : NULL;
            if (w) {
                if (p->ncache == p->capcache) {
                    size_t nc = p->capcache ? p->capcache * 2 : 8;
                    Cached *nc2 = realloc(p->cache, nc * sizeof *nc2);
                    if (nc2) { p->cache = nc2; p->capcache = nc; }
                }
                if (p->ncache < p->capcache) { p->cache[p->ncache].tab = active; p->cache[p->ncache].w = w; p->cache[p->ncache].epoch = ex_ws_epoch(p->ws); p->ncache++; c = &p->cache[p->ncache - 1]; }
                else ex_widget_free(w);
            }
        }
        if (c) ex_widget_add(content, c->w);
    }
    if (!content->first_child) {
        ExWidget *hint = ex_widget_label(p->ui, p->building_side ? "No tab here." : "No tab is open here. Open a note from the file explorer.");
        if (hint) { hint->text_token = EX_COLOR_TEXT_MUTED; hint->pad_x = 2; hint->pad_y = 2; ex_widget_add(content, hint); }
    }
    memset(&gw, 0, sizeof gw);
    if (hdr) {                                                       /* the header: back, forward, the title, the reading switch, the menu */
        gw.back = header_button(p, g, "Navigate back", EX_ICON_ARROW_LEFT, back_click);
        gw.fwd = header_button(p, g, "Navigate forward", EX_ICON_ARROW_RIGHT, fwd_click);
        gw.title = ex_widget_label(p->ui, "");
        gw.read = header_button(p, g, "Toggle reading view", EX_ICON_BOOK, read_click);
        gw.more = header_button(p, g, "Pane menu", EX_ICON_MORE, more_click);
        if (gw.back && gw.fwd && gw.title && gw.read && gw.more) {
            hdr->tag = g; hdr->width = ex_size_grow(); hdr->height = ex_size_token(EX_SIZE_SPACING, 3.5f);
            hdr->bg_token = EX_COLOR_BACKGROUND; hdr->pad_x = 0.5f; hdr->gap = 0.25f; hdr->align_y = 1; hdr->clip = 1;
            gw.title->text_token = EX_COLOR_TEXT_MUTED; gw.title->width = ex_size_grow();
            gw.title->on_tick = title_tick; gw.title->on_tick_user = p;
            ex_widget_add(hdr, gw.back); ex_widget_add(hdr, gw.fwd); ex_widget_add(hdr, gw.title); ex_widget_add(hdr, gw.read); ex_widget_add(hdr, gw.more);
            gw.hdr = hdr;
        } else { ex_widget_free(gw.back); ex_widget_free(gw.fwd); ex_widget_free(gw.title); ex_widget_free(gw.read); ex_widget_free(gw.more); ex_widget_free(hdr); memset(&gw, 0, sizeof gw); }
    }
    ex_widget_add(box, strip);
    if (gw.hdr) ex_widget_add(box, gw.hdr);
    ex_widget_add(box, content);
    gw.group = g; gw.box = box; gw.strip = strip; gw.content = content; gw.tabs = tabs; gw.plus = plus; gw.chev = chev;
    add_group(p, gw);
    return box;
}

static ExWidget *build_node(ExPanes *p, ExId node, int parent_dir, float share) {
    ExWidget *w;
    if (ex_ws_node_kind(p->ws, node) == EX_NODE_GROUP) w = build_group(p, node);
    else {
        size_t i, n = ex_ws_split_count(p->ws, node);
        w = ex_widget_box(p->ui, ex_ws_split_dir(p->ws, node) == EX_SPLIT_VERTICAL, "Split");
        if (!w) return NULL;
        w->tag = node; w->width = ex_size_grow(); w->height = ex_size_grow();
        w->on_mouse = split_mouse; w->on_mouse_user = p;
        for (i = 0; i < n; i++) {
            ExWidget *c = build_node(p, ex_ws_split_child(p->ws, node, i), ex_ws_split_dir(p->ws, node) == EX_SPLIT_HORIZONTAL ? 1 : 0, ex_ws_split_ratio(p->ws, node, i));
            if (c) ex_widget_add(w, c);
        }
    }
    if (w && parent_dir == 1) w->width = ex_size_percent(share);
    else if (w && parent_dir == 0) w->height = ex_size_percent(share);
    return w;
}

/* Does the tab belong to the window these panes show? The main panes also hold the right sidebar's group, which is in no window. */
static int tab_here(const ExPanes *p, ExId tab) {
    const ExTab *t = ex_ws_tab(p->ws, tab);
    ExId w;
    if (!t) return 0;
    w = ex_ws_window_of_node(p->ws, t->group);
    if (p->window == 0 || p->window == ex_ws_main_window(p->ws)) return w == 0 || w == ex_ws_main_window(p->ws);
    return w == p->window;
}

static void drop_stale_content(ExPanes *p) {
    size_t i;
    for (i = 0; i < p->ncache; i++) {
        if (ex_ws_tab(p->ws, p->cache[i].tab) && p->cache[i].epoch == ex_ws_epoch(p->ws) && tab_here(p, p->cache[i].tab)) continue;      /* the state was replaced: the ids mean other tabs now; or the tab went to another window */
        ex_ui_release(p->ui, p->cache[i].w);
        if (p->cache[i].w->parent) ex_widget_remove(p->cache[i].w->parent, p->cache[i].w);
        if (p->hooks.content_closed) p->hooks.content_closed(p, p->cache[i].tab, p->cache[i].w, p->user);
        ex_widget_free(p->cache[i].w);
        p->cache[i] = p->cache[--p->ncache];
        i--;
    }
}

static void rebuild(ExPanes *p) {
    ExWidget *old, *next;
    size_t i;
    ExId main_root = ex_ws_window_root(p->ws, p->window ? p->window : ex_ws_main_window(p->ws));
    int is_main = p->window == 0 || p->window == ex_ws_main_window(p->ws);
    for (i = 0; i < p->ncache; i++)                      /* keep the contents out of the tree that is freed */
        if (p->cache[i].w->parent) ex_widget_remove(p->cache[i].w->parent, p->cache[i].w);
    drop_stale_content(p);
    fit_prune(p);                                        /* what was worked out for tabs that are gone */
    for (old = p->root->first_child; old; old = next) {
        next = old->next;
        ex_ui_release(p->ui, old);
        ex_widget_remove(p->root, old);
        ex_widget_free(old);
    }
    for (old = p->side_root->first_child; old; old = next) {
        next = old->next;
        ex_ui_release(p->ui, old);
        ex_widget_remove(p->side_root, old);
        ex_widget_free(old);
    }
    p->ngroups = 0;
    if (main_root) {
        ExWidget *top = build_node(p, main_root, -1, 1.0f);
        if (top) ex_widget_add(p->root, top);
    }
    if (is_main && ex_ws_side_group(p->ws, EX_SIDE_RIGHT)) {            /* the right sidebar's tabs (5e) */
        ExWidget *sg;
        p->building_side = 1;                                              /* a sidebar is narrow: its tabs are at most 110 px */
        sg = build_node(p, ex_ws_side_group(p->ws, EX_SIDE_RIGHT), -1, 1.0f);
        p->building_side = 0;
        if (sg) ex_widget_add(p->side_root, sg);
    }
    p->built_layout = ex_ws_layout_revision(p->ws);
    p->shown_active = ex_ws_active_group(p->ws);
    sync_headers(p);
    sync_strips(p);                                                      /* the widths from the room the strips had, so the new widgets are right at their first frame */
}

static void refresh_active(ExPanes *p) {
    size_t i;
    ExId ag = ex_ws_active_group(p->ws);
    for (i = 0; i < p->ngroups; i++) {
        ExWidget *c;
        int is_active = p->groups[i].group == ag;
        for (c = (p->groups[i].tabs ? p->groups[i].tabs : p->groups[i].strip)->first_child; c; c = c->next)
            if (c->on_mouse == tab_mouse) c->text_token = c->selected && is_active ? EX_COLOR_TEXT : EX_COLOR_TEXT_MUTED;
    }
    p->shown_active = ag;
}

void ex_panes_update(ExPanes *p) {
    if (p->built_layout != ex_ws_layout_revision(p->ws) || p->root->first_child == NULL) rebuild(p);
    else if (p->shown_active != ex_ws_active_group(p->ws)) refresh_active(p);
    sync_headers(p);
    sync_strips(p);
}

ExPanes *ex_panes_create_window(ExUi *ui, ExWorkspace *ws, const ExPanesHooks *hooks, void *user, ExId window);
ExPanes *ex_panes_create(ExUi *ui, ExWorkspace *ws, const ExPanesHooks *hooks, void *user) { return ex_panes_create_window(ui, ws, hooks, user, 0); }

ExPanes *ex_panes_create_window(ExUi *ui, ExWorkspace *ws, const ExPanesHooks *hooks, void *user, ExId window) {
    ExPanes *p = calloc(1, sizeof *p);
    if (!p) return NULL;
    p->ui = ui; p->ws = ws; p->user = user; p->window = window;
    if (hooks) p->hooks = *hooks;
    p->root = ex_widget_box(ui, 0, "Panes");
    p->side_root = ex_widget_box(ui, 1, "Sidebar tabs");
    if (!p->root || !p->side_root) { ex_widget_free(p->root); ex_widget_free(p->side_root); free(p); return NULL; }
    p->side_root->width = ex_size_grow(); p->side_root->height = ex_size_grow();
    p->root->width = ex_size_grow();
    p->root->height = ex_size_grow();
    p->built_layout = (unsigned long)-1;
    p->header_visible = 1;
    return p;
}

ExWidget *ex_panes_root(ExPanes *p) { return p->root; }
ExWidget *ex_panes_side_root(ExPanes *p) { return p->side_root; }

void ex_panes_free(ExPanes *p) {
    size_t i;
    if (!p) return;
    for (i = 0; i < p->ncache; i++) {            /* detach so freeing the tree does not free them twice */
        if (p->cache[i].w->parent) ex_widget_remove(p->cache[i].w->parent, p->cache[i].w);
        ex_ui_release(p->ui, p->cache[i].w);         /* the UI must not keep the focus or a press on a widget that is freed below: ex_panels_free walks the focus' parents afterwards, and on a freed one it could loop for ever (found when the allocations of the editor changed) */
        if (p->hooks.content_closed) p->hooks.content_closed(p, p->cache[i].tab, p->cache[i].w, p->user);
        ex_widget_free(p->cache[i].w);
    }
    /* the root widget belongs to whoever put it in a window; if it never was, free it here */
    if (!p->root->parent) { ex_ui_release(p->ui, p->root); ex_widget_free(p->root); }
    if (!p->side_root->parent) { ex_ui_release(p->ui, p->side_root); ex_widget_free(p->side_root); }
    for (i = 0; i < p->nfits; i++) fit_reset(&p->fits[i]);
    fit_reset(&p->scratch);
    free(p->fits);
    free(p->groups); free(p->cache);
    free(p);
}

/* ---- sidebars ---- */

typedef struct SidebarState { ExUi *ui; ExWorkspace *ws; ExSide side; int dragging, keep_width; float origin; ExWidget *sidebar, *divider, *line, *edge, *eline; } SidebarState;

/* The widest the sidebar can be, in pixels at 100%: the window minus the ribbon and the other sidebar. When the other sidebar is
 * shown, the main text view between them may shrink all the way to its two divider strips (its text wraps down to one character a
 * row, then only the handle is left; GitHub issue 2). When the other sidebar is hidden, the main text view keeps 240 px. */
static float sidebar_limit(const SidebarState *st) {
    ExRenderer *r = ex_ui_renderer(st->ui);
    int ww, wh;
    float scale = ex_renderer_scale(r), other = 0.0f, ribbon, room, keep;
    ExSide o = st->side == EX_SIDE_LEFT ? EX_SIDE_RIGHT : EX_SIDE_LEFT;
    ex_renderer_size(r, &ww, &wh);
    ribbon = (float)ex_theme_size(ex_ui_theme(st->ui), EX_SIZE_RIBBON_WIDTH);
    if (ex_ws_sidebar_visible(st->ws, o)) { other = (float)ex_ws_sidebar_width(st->ws, o); keep = 12.0f; }
    else keep = 240.0f;
    room = (float)ww / (scale > 0 ? scale : 1.0f) - ribbon - other - keep;
    return room < (float)EX_SIDEBAR_MIN_WIDTH ? (float)EX_SIDEBAR_MIN_WIDTH : room;
}

int ex_sidebar_fill(ExWidget *sb) {
    SidebarState *st = sb ? sb->owned : NULL;
    int old;
    if (!st) return 0;
    old = ex_ws_sidebar_width(st->ws, st->side);
    ex_ws_set_sidebar(st->ws, st->side, 1, (int)sidebar_limit(st));
    ex_sidebar_sync(sb);
    return old;
}

void ex_sidebar_sync(ExWidget *sb) {
    SidebarState *st = sb->owned;
    float w = (float)ex_ws_sidebar_width(st->ws, st->side), lim = sidebar_limit(st);
    int visible = ex_ws_sidebar_visible(st->ws, st->side);
    sb->hidden = !visible;
    sb->width = ex_size_px(st->ui, w > lim ? lim : w);                 /* a window that shrinks does not push the text out; the width comes back when it grows */
    if (st->divider) st->divider->hidden = !visible;
    if (st->edge) st->edge->hidden = visible;                       /* a hidden sidebar leaves a handle at the window's edge to pull it back */
    if (st->line) st->line->bg_token = st->dragging ? EX_COLOR_ACCENT : EX_COLOR_BORDER;
    if (st->eline) st->eline->bg_token = st->dragging ? EX_COLOR_ACCENT : EX_COLOR_BORDER;     /* the handle of a hidden sidebar looks like the divider of a shown one */
}

/* Where a drag has reached, as the sidebar's width in pixels at 100%. It is measured from the sidebar's outer edge (the window's edge
 * on the right, the left end of the sidebar on the left), which is noted when the press happens: the layout is up to date then, but
 * several drag events can arrive before the next frame, when the sidebar's own position is not. */
static float drag_width(const SidebarState *st, float x) {
    float scale = ex_renderer_scale(ex_ui_renderer(st->ui));
    if (scale <= 0) scale = 1.0f;
    return (st->side == EX_SIDE_RIGHT ? st->origin - x : x - st->origin) / scale;
}

/* The outer edge of the sidebar, or of its handle when it is hidden. */
static void note_origin(SidebarState *st) {
    int visible = ex_ws_sidebar_visible(st->ws, st->side);
    ExWidget *w = visible ? st->sidebar : st->edge;
    st->keep_width = ex_ws_sidebar_width(st->ws, st->side);
    if (!w) { st->origin = 0; return; }
    st->origin = st->side == EX_SIDE_RIGHT ? w->x + w->w : w->x;
}

/* A drag of a sidebar's edge: wider or narrower as far as the window allows; pulled in nearly all the way it hides (its width is
 * kept for when it comes back), and pulled out again from the window's edge it shows. */
static void drag_to(SidebarState *st, float px) {
    float lim = sidebar_limit(st);
    if (px < 60.0f) {
        if (ex_ws_sidebar_visible(st->ws, st->side)) ex_ws_set_sidebar(st->ws, st->side, 0, st->keep_width);
        return;
    }
    if (px > lim) px = lim;
    ex_ws_set_sidebar(st->ws, st->side, 1, (int)px);
    st->sidebar->width = ex_size_px(st->ui, (float)ex_ws_sidebar_width(st->ws, st->side));
}

/* The strip between a sidebar and the text, and the handle at the window's edge of a hidden sidebar: press and drag. */
static int divider_mouse(ExWidget *w, ExMouse kind, float x, float y, ExWidget *under, void *user) {
    SidebarState *st = user;
    (void)y; (void)under; (void)w;
    if (kind == EX_MOUSE_DOWN) {
        st->dragging = 1;
        note_origin(st);
        return 1;
    }
    if (!st->dragging) return 1;
    if (kind == EX_MOUSE_DRAG) drag_to(st, drag_width(st, x));
    else st->dragging = 0;
    return 1;
}

/* The inner edge of the sidebar itself also grabs (4 px), as before the divider strip existed. */
static int sidebar_mouse(ExWidget *w, ExMouse kind, float x, float y, ExWidget *under, void *user) {
    SidebarState *st = user;
    ExRenderer *r = ex_ui_renderer(st->ui);
    float reach = (float)ex_px(r, 4);
    (void)y; (void)under;
    if (kind == EX_MOUSE_DOWN) {
        float edge = st->side == EX_SIDE_LEFT ? w->x + w->w : w->x;
        if (fabsf(x - edge) <= reach) { st->dragging = 1; note_origin(st); return 1; }
        return 0;
    }
    if (!st->dragging) return 1;
    if (kind == EX_MOUSE_DRAG) drag_to(st, drag_width(st, x));
    else st->dragging = 0;
    return 1;
}

ExWidget *ex_sidebar_divider_create(ExWidget *sidebar) {
    SidebarState *st = sidebar ? sidebar->owned : NULL;
    ExWidget *d, *line;
    if (!st) return NULL;
    d = ex_widget_box(st->ui, 1, "Resize sidebar");
    line = ex_widget_box(st->ui, 1, "Resize line");
    if (!d || !line) return d;
    d->width = ex_size_px(st->ui, 6); d->height = ex_size_grow(); d->align_x = 1;
    d->cursor = 1;                                                      /* the pointer shows it can be dragged sideways */
    d->on_mouse = divider_mouse; d->on_mouse_user = st;
    line->width = ex_size_px(st->ui, 1); line->height = ex_size_grow(); line->bg_token = EX_COLOR_BORDER;
    ex_widget_add(d, line);
    st->divider = d; st->line = line;
    return d;
}

/* The handle of a hidden sidebar, at the window's edge (put it last in the row for the right sidebar, before the left sidebar for the left one). It looks like the divider of a shown
 * sidebar, and like the two dividers that are all that is left of a main text view squeezed away: a thin line in the colour of borders in the middle of a narrow strip (the strip is
 * what is grabbed), and the accent colour while it is dragged. */
ExWidget *ex_sidebar_edge_create(ExWidget *sidebar) {
    SidebarState *st = sidebar ? sidebar->owned : NULL;
    ExWidget *e, *line;
    if (!st) return NULL;
    e = ex_widget_box(st->ui, 1, st->side == EX_SIDE_RIGHT ? "Show right sidebar" : "Show left sidebar");
    line = ex_widget_box(st->ui, 1, "Show sidebar line");
    if (!e) return NULL;
    e->width = ex_size_px(st->ui, 6); e->height = ex_size_grow(); e->align_x = 1;
    e->cursor = 1;
    e->on_mouse = divider_mouse; e->on_mouse_user = st;
    e->hidden = ex_ws_sidebar_visible(st->ws, st->side);
    if (line) {
        line->width = ex_size_px(st->ui, 1); line->height = ex_size_grow(); line->bg_token = EX_COLOR_BORDER;
        ex_widget_add(e, line);
    }
    st->edge = e; st->eline = line;
    return e;
}

static void free_sidebar_state(void *p) { free(p); }

ExWidget *ex_sidebar_create(ExUi *ui, ExWorkspace *ws, ExSide side, ExWidget *content, const char *name) {
    ExWidget *sb = ex_widget_box(ui, 1, name);
    SidebarState *st = calloc(1, sizeof *st);
    if (!sb || !st) { free(st); return sb; }
    st->ui = ui; st->ws = ws; st->side = side;
    sb->owned = st; sb->free_owned = free_sidebar_state;
    sb->height = ex_size_grow();
    sb->clip = 1;
    st->sidebar = sb;
    sb->on_mouse = sidebar_mouse; sb->on_mouse_user = st;
    if (content) ex_widget_add(sb, content);
    ex_sidebar_sync(sb);
    return sb;
}
