/* tab_strip (W2, ISSUES 43): a pane's tab strip with more tabs than fit. The tabs shrink to a least width and then the strip scrolls sideways; the "+" and the
 * list chevron stay at its right end; the active tab, a tab that gets the keyboard focus and a tab that is opened are brought into view; the place the strip
 * is scrolled to survives the widgets being made again; every tab stays in the tree as a button with its whole title; dropping a tab on a scrolled strip
 * puts it where the pointer is. Pure widget test: panes, workspace and UI on a dummy driver. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "exhaust_panes.h"
#include "exhaust_platform.h"

/* Under the sanitizers everything runs several times slower: the frame limits are ten times as long (as in frame_budget). */
#if defined(__SANITIZE_ADDRESS__)
#define SANITIZED 1
#elif defined(__has_feature)
#if __has_feature(address_sanitizer)
#define SANITIZED 1
#endif
#endif
#ifndef SANITIZED
#define SANITIZED 0
#endif

static int failures;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

static ExUi *ui;
static ExWorkspace *ws;
static ExPanes *panes;
static ExWidget *root;
static float g_w = 400.0f;
static int lists; static ExId list_group; static float list_y;
static ExWidget *tabs, *strip, *plus, *chev;      /* found again after every settle: the widgets are made again with each change of the layout */

static ExWidget *make_content(ExPanes *p, const ExTab *tab, void *user) { (void)p; (void)user; return ex_widget_label(ui, tab->path); }
static void new_tab(ExPanes *p, ExId group, void *user) { (void)p; (void)group; (void)user; }
static void tab_list(ExPanes *p, ExId group, float x, float y, void *user) { (void)p; (void)x; (void)user; lists++; list_group = group; list_y = y; }

static ExWidget *find(ExWidget *w, const char *name) {
    for (; w; w = w->next) {
        ExWidget *f;
        if (w->name && strcmp(w->name, name) == 0) return w;
        f = find(w->first_child, name);
        if (f) return f;
    }
    return NULL;
}
/* The buttons named "Tab: ..." under a widget, in tree order. */
static size_t tab_buttons(ExWidget *w, ExWidget **out, size_t cap) {
    size_t n = 0;
    for (; w; w = w->next) {
        if (w->type == EX_WIDGET_BUTTON && w->name && !strncmp(w->name, "Tab: ", 5) && n < cap) out[n++] = w;
        if (w->first_child) n += tab_buttons(w->first_child, out + (n < cap ? n : cap), n < cap ? cap - n : 0);
    }
    return n;
}
static ExWidget *button_of(ExId tab) {
    ExWidget *all[64];
    size_t i, n = tab_buttons(root, all, 64);
    for (i = 0; i < n; i++) if (all[i]->tag == tab) return all[i];
    return NULL;
}

static void frame(void) { ex_panes_update(panes); ex_ui_layout(ui, root, g_w, 300.0f); }
static void refind(void) { strip = find(root, "Tabs"); tabs = find(root, "Open tabs"); plus = find(root, "New tab"); chev = find(root, "Show open tabs"); }
/* A few frames: the widgets are made, their widths worked out from the first layout, laid out again, and a tab brought into view from that. */
static void settle(void) { int i; for (i = 0; i < 6; i++) frame(); refind(); }

static int in_view(ExId tab) {
    ExWidget *b = button_of(tab), *x;
    float right;
    if (!b || b->w <= 0) return 0;
    x = b->next && b->next->tag == b->tag ? b->next : NULL;                   /* its close button */
    right = x ? x->x + x->w : b->x + b->w;
    return b->x >= tabs->x - 0.5f && right <= tabs->x + tabs->w + 0.5f;
}

static ExId open_tab(const char *fmt, int n) {
    char path[160];
    snprintf(path, sizeof path, fmt, n);
    return ex_ws_new_tab(ws, 0, path, "note");
}

static void fresh(float w) {
    ExPanesHooks hooks;
    if (panes) { ex_panes_free(panes); panes = NULL; }
    if (ws) { ex_ws_free(ws); ws = NULL; }
    ws = ex_ws_create();
    memset(&hooks, 0, sizeof hooks);
    hooks.make_content = make_content; hooks.new_tab = new_tab; hooks.tab_list = tab_list;
    panes = ex_panes_create(ui, ws, &hooks, NULL);
    root = ex_panes_root(panes);
    g_w = w;
    lists = 0;
}

int main(void) {
    ExTheme theme;
    ExRenderer *r;
    ExId ids[40], g;
    ExWidget *all[64];
    size_t i, n;
    int k;
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    SDL_SetHint(SDL_HINT_RENDER_DRIVER, "software");
    ex_theme_init_builtin(&theme, EX_THEME_DARK);
    r = ex_renderer_create("tab strip", 1000, 600);
    if (!r) { fprintf(stderr, "renderer: %s\n", ex_render_error()); return 1; }
    ui = ex_ui_create(r, &theme, 16.0f);

    /* ---- thirty tabs with long titles in 400 px ---- */
    fresh(400.0f);
    for (k = 0; k < 30; k++) ids[k] = open_tab("notes/A very long note title that cannot fit %02d.md", k);
    g = ex_ws_active_group(ws);
    settle();
    CHECK(strip && tabs && plus && chev);
    if (!strip || !tabs || !plus || !chev) return 1;
    CHECK(!chev->hidden && fabsf(strip->w - 400.0f) < 1.0f);
    CHECK(tabs->hscroll && tabs->clip);
    n = tab_buttons(root, all, 64);
    CHECK(n == 30);                                                                    /* every tab is in the tree: a screen reader lists them all */
    for (i = 0; i < n; i++) {
        CHECK(all[i]->w >= 79.0f && all[i]->w <= 200.5f);                              /* shrunk to the least width, never past the largest */
        CHECK(all[i]->name && strstr(all[i]->name, "that cannot fit"));                /* the accessible name has the whole title... */
        CHECK(all[i]->text && strlen(all[i]->text) < strlen(all[i]->name) - 5);        /* ...what is drawn is cut */
        CHECK(!all[i]->hidden);
    }
    CHECK(ex_ui_hscroll_max(tabs) > 500.0f);                                           /* 30 tabs at 80 px and more do not fit in 400 */
    CHECK(tabs->x + tabs->w <= plus->x + 0.5f && plus->x + plus->w <= chev->x + 0.5f && chev->x + chev->w <= strip->x + strip->w + 0.5f);   /* + and the chevron: fixed at the right end */
    CHECK(in_view(ids[29]));                                                     /* the tab that was opened last is active: in view */
    CHECK(tabs->scroll_x > 0.0f);

    /* an earlier tab becomes active: it comes into view; the first one at the very start */
    ex_ws_activate(ws, ids[0]); settle();
    CHECK(in_view(ids[0]) && tabs->scroll_x < 0.5f);
    ex_ws_activate(ws, ids[14]); settle();
    CHECK(in_view(ids[14]) && tabs->scroll_x > 100.0f);
    ex_ws_activate(ws, ids[29]); settle();
    CHECK(in_view(ids[29]) && fabsf(tabs->scroll_x - ex_ui_hscroll_max(tabs)) < 1.0f);

    /* the keyboard moves to a tab that is out of sight: it is brought into view */
    ex_ui_hscroll(ui, tabs, -1.0e6f); frame(); frame();
    CHECK(tabs->scroll_x < 0.5f && !in_view(ids[29]));                           /* the wheel moved it away: nothing pulls it back */
    settle();
    CHECK(tabs->scroll_x < 0.5f);
    ex_ui_set_focus(ui, button_of(ids[29]));
    settle();
    CHECK(in_view(ids[29]));
    ex_ui_set_focus(ui, NULL);

    /* the wheel: the box under the pointer scrolls, and the place survives the widgets being made again (a pin changes the layout) */
    CHECK(ex_ui_hscroll_at(root, tabs->x + tabs->w / 2, tabs->y + tabs->h / 2) == tabs);
    CHECK(ex_ui_hscroll_at(root, plus->x + plus->w / 2, plus->y + plus->h / 2) == NULL);
    ex_ws_activate(ws, ids[14]); settle();
    {
        float before = tabs->scroll_x, after;
        CHECK(ex_ui_hscroll(ui, tabs, -90.0f) == 1);
        frame(); frame();
        before = tabs->scroll_x;
        CHECK(before > 20.0f);
        ex_ws_set_pinned(ws, ids[3], 1);                                                /* the layout changes: every widget is made again */
        settle();
        after = tabs->scroll_x;
        CHECK(fabsf(after - before) < 30.0f);                                          /* a pinned tab has no close button: a little narrower, not back at 0 */
        CHECK(after > 10.0f);
    }

    /* the chevron asks for the list of the pane */
    ex_ui_mouse(ui, root, EX_MOUSE_DOWN, chev->x + chev->w / 2, chev->y + chev->h / 2, 0, 1);
    ex_ui_mouse(ui, root, EX_MOUSE_UP, chev->x + chev->w / 2, chev->y + chev->h / 2, 0, 1);
    CHECK(lists == 1 && list_group == g && list_y >= chev->y + chev->h - 1.0f);

    /* dropping a tab on the scrolled strip: before the first tab whose middle is to the right of the pointer, the hidden ones counted */
    ex_ws_activate(ws, ids[29]); settle();
    {
        ExWidget *b = button_of(ids[29]);
        float x1 = tabs->x + 4.0f, y1 = b->y + b->h / 2;
        size_t want = 0, place = 0, m;
        ExWidget *t[64];
        CHECK(b != NULL);
        m = tab_buttons(root, t, 64);
        for (i = 0; i < m; i++) if (t[i]->tag != ids[29] && t[i]->x + t[i]->w / 2 < x1) want++;
        CHECK(want > 3);                                                                /* several tabs are scrolled out to the left of the pointer */
        ex_ui_mouse(ui, root, EX_MOUSE_DOWN, b->x + b->w / 2, y1, 0, 1);
        ex_ui_mouse(ui, root, EX_MOUSE_DRAG, (b->x + x1) / 2, y1, 0, 1);
        ex_ui_mouse(ui, root, EX_MOUSE_DRAG, x1, y1, 0, 1);
        ex_ui_mouse(ui, root, EX_MOUSE_UP, x1, y1, 0, 1);
        for (i = 0; i < ex_ws_group_tab_count(ws, g); i++) if (ex_ws_group_tab(ws, g, i) == ids[29]) place = i;
        CHECK(place == want);
    }

    /* ---- few tabs with short titles: nothing shrinks, nothing scrolls ---- */
    fresh(600.0f);
    for (k = 0; k < 3; k++) ids[k] = open_tab("n%d.md", k);
    settle();
    n = tab_buttons(root, all, 64);
    CHECK(n == 3 && ex_ui_hscroll_max(tabs) < 0.5f && !chev->hidden);
    for (i = 0; i < n; i++) CHECK(all[i]->w < 90.0f);                                   /* as wide as "n0", not stretched */
    CHECK(tabs->w < 200.0f && plus->x - (tabs->x + tabs->w) < 6.0f);                    /* the + follows the last tab while they fit, not at the far end of the strip */
    ex_ws_close_tab(ws, ids[1]); ex_ws_close_tab(ws, ids[2]);
    settle();
    CHECK(chev->hidden);                                                                /* a list of one tab is no use */

    /* ---- four long titles in 600 px: they shrink to one width and fit, no scrolling ---- */
    fresh(600.0f);
    for (k = 0; k < 4; k++) ids[k] = open_tab("A medium length title for a note %d.md", k);
    settle();
    n = tab_buttons(root, all, 64);
    CHECK(n == 4 && ex_ui_hscroll_max(tabs) < 1.0f);
    for (i = 0; i < n; i++) CHECK(all[i]->w >= 79.0f && all[i]->w < 199.0f && fabsf(all[i]->w - all[0]->w) < 1.5f);
    CHECK(in_view(ids[0]) && in_view(ids[3]));
    {   /* the room changes: the widths follow it, in both directions */
        float narrow, wide;
        g_w = 330.0f; settle();
        n = tab_buttons(root, all, 64);
        narrow = all[0]->w;
        CHECK(narrow >= 79.0f && narrow < 130.0f);
        g_w = 1200.0f; settle();
        n = tab_buttons(root, all, 64);
        wide = all[0]->w;
        CHECK(wide > narrow + 20.0f && wide <= 200.5f && ex_ui_hscroll_max(tabs) < 0.5f);
    }

    /* ---- a title that is short enough keeps its size while the long ones shrink ---- */
    fresh(500.0f);
    ids[0] = open_tab("Hi.md", 0);
    for (k = 1; k < 5; k++) ids[k] = open_tab("A medium length title for a note %d.md", k);
    settle();
    n = tab_buttons(root, all, 64);
    CHECK(n == 5);
    CHECK(button_of(ids[0])->w < button_of(ids[1])->w - 20.0f);                         /* "Hi" is not stretched to the width of the others */

    /* ---- the frame budget (AGENTS.md): 300 tabs, the pane resized every frame (the widths are worked out again each time), the work of a frame under 16 ms ---- */
    fresh(600.0f);
    for (k = 0; k < 300; k++) { ids[k % 40] = open_tab("notes/A long note title that cannot fit %03d.md", k); }
    {   /* the titles are cut a few frames at a time, the ones that show first; the frames are asked for until it is done */
        int calm = 0, frames = 0;
        size_t shown;
        ExWidget *t[400];
        while (calm < 2 && frames < 200) { frame(); if (ex_ui_take_frame_request()) calm = 0; else calm++; frames++; }
        refind();
        fprintf(stderr, "tab strip, 300 tabs: settled after %d frames\n", frames);
        CHECK(frames < 60);
        shown = tab_buttons(root, t, 400);
        CHECK(shown == 300);
        for (i = 0; i < shown; i++) {                                                   /* every title has been cut to its tab, none is left as the stand-in */
            float tw = ex_text_measure(r, ex_ui_font(ui, t[i]->font_token, t[i]->bold), ex_ui_base_size(ui) * t[i]->text_scale, t[i]->text, strlen(t[i]->text));
            if (!(tw + 16.0f <= t[i]->w + 0.5f)) { CHECK(tw + 16.0f <= t[i]->w + 0.5f); break; }
        }
    }
    {
        double worst = 0.0, total = 0.0;
        int f;
        for (f = 0; f < 40; f++) {
            double t0, t1;
            g_w = 500.0f + (float)(f % 20) * 7.0f;                                      /* a different room every frame: the worst case */
            t0 = ex_platform_work_ms();
            frame();
            t1 = ex_platform_work_ms();
            if (t1 - t0 > worst) worst = t1 - t0;
            total += t1 - t0;
        }
        fprintf(stderr, "tab strip, 300 tabs, a new width every frame: worst %.2f ms, mean %.2f ms\n", worst, total / 40.0);
        CHECK(worst < (SANITIZED ? 160.0 : 16.0));
        worst = 0.0;
        for (f = 0; f < 20; f++) {                                                      /* a tab switch makes every widget again; what was cut before is kept */
            double t0, t1;
            ex_ws_activate(ws, ids[(f * 7) % 40]);
            t0 = ex_platform_work_ms();
            frame();
            t1 = ex_platform_work_ms();
            if (f >= 2 && t1 - t0 > worst) worst = t1 - t0;                             /* the first two may cut the titles that were not known yet */
        }
        fprintf(stderr, "tab strip, 300 tabs, a tab switch: worst %.2f ms\n", worst);
        CHECK(worst < (SANITIZED ? 160.0 : 16.0));
    }

    /* ---- the list the chevron opens: a row selected before the list has a size is scrolled to when it is first drawn ---- */
    {
        ExWidget *list = ex_widget_list(ui, "Open tabs"), *box = ex_widget_box(ui, 1, "box");
        size_t row;
        float rh;
        box->width = ex_size_grow(); box->height = ex_size_grow();
        list->height = ex_size_px(ui, 120);
        for (row = 0; row < 40; row++) { ExListRow lr; char t[40]; memset(&lr, 0, sizeof lr); snprintf(t, sizeof t, "Row %zu", row); lr.text = t; ex_list_add(list, &lr); }
        ex_list_select(list, 35);                                                        /* the dialogs do this before the first layout */
        ex_widget_add(box, list);
        ex_ui_layout(ui, box, 400.0f, 300.0f);
        ex_ui_draw(ui, box, 1);
        rh = ex_list_row_height(list);
        CHECK(list->h > 0 && ex_list_scroll_y(list) > 0.0f);
        CHECK(35.0f * rh >= ex_list_scroll_y(list) - 0.5f && 36.0f * rh <= ex_list_scroll_y(list) + list->h + 0.5f);   /* row 35 is inside the window of rows */
        ex_ui_release(ui, box);
        ex_widget_free(box);
    }

    ex_panes_free(panes); ex_ws_free(ws);
    ex_ui_free(ui); ex_theme_free(&theme); ex_renderer_destroy(r);
    if (failures) { fprintf(stderr, "%d check(s) failed\n", failures); return 1; }
    printf("tab_strip ok\n");
    return 0;
}
