#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <hb.h>

#include "editor_fold.h"
#include "exhaust_reading.h"
#include "reading_view.h"
#include "editor_layout.h"
#include "exhaust_editor.h"
#include "exhaust_find.h"
#include "exhaust_markdown.h"
#include "exhaust_platform.h"
#include "exhaust_calendar.h"
#include "exhaust_datefmt.h"
#include "exhaust_props.h"
#include "exhaust_propsuggest.h"
#include "exhaust_slash.h"
#include "exhaust_spell.h"
#include "exhaust_shape.h"

#define CACHE_LINES 96

typedef struct CachedLine {
    char *text;
    size_t len;
    int px;
    uint32_t font;
    ExShaped sh;
    unsigned long used;
    int valid;
} CachedLine;

/* The layout of a line in source mode or live preview (runs, shaped text) kept while nothing it depends on has changed: the text (the document's version, which also
 * stands for its Markdown tokens), the selections (live preview shows the syntax where the carets are), the size, the scale, the font and the fonts the system offered
 * as a fallback, the mode. Every place that wants a line's x positions used to build it again (and shape its text again): a frame did that two or three times for each
 * line on screen, whether or not anything had changed. */
/* The rows a line wraps into, kept by the layout they were made from (its id stands for the text, the carets, the size, the font and the mode) and the width:
 * a frame asked for the rows of every line on screen again, and a long paragraph has thousands of them. */
#define WRAP_CACHE 16
typedef struct WCEntry { unsigned long lid, used; size_t line; float avail; size_t *start; float *x; size_t n; } WCEntry;

#define LAYOUT_CACHE 96
typedef struct LCEntry { LLine *l; size_t line, ls, le; const ExDoc *doc; unsigned long ver, sel, fontgen, used; float size, scale; int mode; uint32_t font; } LCEntry;

/* Rendered blocks of live preview: a table, an equation, a Mermaid diagram, a picture on a line of its own and the properties are drawn as the reading view draws
 * them while the caret is outside, and show their source while it is inside. A block is its lines [first, last]: the lines after the first are hidden (as in a fold) and
 * the first takes as many rows as the picture is high. */
enum { BK_TABLE = 1, BK_MATH, BK_MERMAID, BK_IMAGE, BK_PROPS };
typedef struct Blk { size_t first, last; int kind; uint32_t hash; int shown; } Blk;
#define BVIEWS 24
typedef struct BView { uint32_t hash; int kind; ExReadingView *v; float h; unsigned long used; } BView;
typedef struct PInfo { char *name, *value; int type, fixed; } PInfo;       /* a property of the drawn properties table (W6b) */

struct ExEditor {
    char *(*html_fn)(void *user);           /* paste_html_as_markdown: the clipboard's formatted text as Markdown, or NULL */
    void *html_user;
    int (*paste_hook)(void *user);          /* paste with no text on the clipboard: the application may take a picture (returns 1) */
    void *paste_user;
    ExDoc *doc;
    ExFont *font;
    float size;
    int line_pct;
    float vx, vy, vw, vh;       /* viewport, pixels */
    float scroll_y;
    float frame_x, frame_w;     /* the widget's whole width: the scroll bar stands at its right edge, not at the edge of a narrower column */
    int sb_drag; float sb_grab;  /* the scroll bar thumb is being dragged, and where in it the pointer took it */
    char placeholder[96];       /* faint text shown in an empty note */
    int hover_in; float hover_y;   /* the pointer is over the editor, at this y (window pixels): that line shows its fold marker (ISSUES 89) */
    float scroll_pend;          /* pixels of a wheel turn still to scroll: the view eases towards them, a frame at a time */
    float head;                 /* height of a header widget (the inline title) above the first row: it scrolls with the text */
    char composition[512];
    int ime_active;                         /* an input method has composed text since the last commit: the commit is never paired or wrapped (W4) */
    float *goal;                 /* per selection: x to keep while moving vertically; <0 none */
    size_t ngoal;
    int last_vertical;
    ExClipboard clip;
    int have_clip;
    CachedLine cache[CACHE_LINES];
    unsigned long tick;
    LCEntry lc[LAYOUT_CACHE]; unsigned long lc_tick;
    WCEntry wc[WRAP_CACHE]; unsigned long wc_tick;
    ExEditorStats stats;         /* counts of work done, for the tests that check what a frame costs (counts, not clocks) */
    size_t drag_anchor;
    int dragging;
    unsigned long caret_dirty;
    int readonly;
    ExEditorMode mode;
    ExMd *md;                    /* tokens of the document, for the modes that style it */
    const ExDoc *md_doc;
    unsigned long md_version;
    int md_valid;
    int md_chg; size_t md_chg_lo, md_chg_hi;     /* the range of the text whose tokens changed since the rows were last measured (ex_md_update's answer): lines in it are measured again (ISSUES 89) */
    /* folding: the regions that can be folded (from the tokens), which of them are folded (by the byte offset
     * where their hidden lines start, moved along with the edits), and the hidden line ranges that follow */
    int fold_headings, fold_lists;
    ExFolds folds;
    int line_numbers, indent_guides;   /* the settings of the same names (editor.line_numbers, editor.indent_guides) */
    int week_start;                    /* the calendar's first day of the week, 0 Sunday to 6 Saturday ([general] first_day_of_week) */
    int heading_air;                            /* a heading takes a blank row above its text in live preview (on for note editors) */
    int blocks_on, props_mode;                  /* draw blocks (live preview with wrap only); properties: 0 visible, 1 hidden, 2 source */
    Blk *blk; size_t nblk, capblk;
    unsigned long blk_version; int blk_valid; unsigned long blk_sig;
    BView bv[BVIEWS]; unsigned long btick;
    ExReadingMedia bmedia; int have_media;
    void (*blink)(int kind, const char *target, void *user); void *blink_user;   /* a click on a link or card inside a drawn block */
    ExReadingView *bcap;                         /* the drawn block that took a press, until the release */
    int tc_valid, tc_ok; size_t tc_first; unsigned long tc_ver;   /* the last check that a drawn table's lines are all table rows (W5) */
    int tv_valid, tv_ok; uint32_t tv_hash; size_t tv_nc;          /* the last check that a drawn table's picture and source agree (W5) */
    int cell_drag; size_t cell_s, cell_e, cell_anchor; float cell_tx; ExFont *cell_font;   /* a press in a cell: the drag stays in its text (W5) */
    int lp_pend, lp_skip; float lp_x, lp_y; char lp_target[300], lp_heading[200], lp_block[100];   /* a press on a link in live preview: it follows the link on release unless the pointer moved (GitHub 4, 6) */
    float cell_hs;                               /* how far the text of the active cell is scrolled sideways, as last drawn */
    struct { int on, adding, bad, drag, chips; size_t row; char name[200]; unsigned long ver; ExEditor *fe; ExDoc *fd;
             char **items; size_t nitems, capitems; struct { float x, y, w, h; } *pos; size_t cappos;
             ExCalendar *cal; int cal_kind, cal_press;
             ExPropHit hits[8]; size_t nhits; int hsel, hkind; float sx, sy, sw, srow; } pe;                  /* the suggestions under the box (W6e) */   /* the edit box of a drawn property (W6b); chips: a list's items, and fe is the field for the next one (W6c) */
    PInfo *pi; size_t pi_n; uint32_t pi_hash; int pi_ok, pi_valid;                        /* the rows of the drawn properties, for the block text with this hash */
    int (*ptype_fn)(void *user, const char *name); void *ptype_user;                      /* the vault's type of a property name, or -1 */
    ExPropSuggestFn psug_fn; void *psug_user;    /* where the box of a property gets the names and values the vault uses (W6e) */
    int psug_off;                                /* [editor] property_suggestions off: the box offers nothing (the vault's types are still read) */
    char force_name[200]; int force_type;        /* a property just added under a name the vault knows: the type its value box takes (the note holds only an empty value) */
    int tight;                                   /* the editor is a small box (the property's edit box): little room at the sides */
    ExSmartOptions smart;       /* smart lists and auto-pairing (all off until the application turns them on) */
    unsigned long folds_version;
    int folds_valid;
    size_t *folded;
    size_t nfolded, capfolded;
    unsigned long folded_version;
    ExFormatOptions fmt;
    ExSlashMenu *slash;           /* not owned */
    int slash_open;
    size_t slash_start;           /* offset of the "/" that opened the menu */
    ExLinkSuggestFn link_fn; void *link_user;
    ExLinkFormatFn link_fmt; void *link_fmt_user;      /* writes the link of a chosen item the way the settings ask (W8) */
    ExEditorLinkClickFn link_click; void *link_click_user;
    int link_open, link_md; size_t link_start;       /* the offset after the "[[" that opened the list */
    ExLinkSuggestion link_items[8]; size_t link_n, link_sel;
    float sp_x, sp_y, sp_w, sp_rowh;   /* the popup as last drawn, for clicks */
    size_t sp_first, sp_rows;
    ExSpell *spell;               /* not owned */
    struct { unsigned long h; char w[32]; signed char ok; } scache[256];   /* results for words seen lately: 1 correct, 0 wrong */
    struct ExFind *find;         /* matches to highlight (not owned) */
    struct { size_t s, e; } *hl;  /* the matches in the lines drawn last */
    size_t nhl, caphl;
    int rect;                    /* a rectangular selection is being dragged from (rect_x, rect_y) */
    float rect_x, rect_y;
    struct { size_t first, last; } *hid;
    size_t nhid;
    /* soft wrap: a long line is shown on several rows, cut where the viewport is full */
    int wrap;
    uint32_t *nseg; size_t wn;   /* the rows each line takes; 0: not measured yet (an estimate stands in) */
    uint32_t *est;               /* the estimate for a line not measured yet, worked out once (0: not yet): it took two lookups in the text for each line, at every call of wrap_prefix */
    size_t *vpre; int vpre_ok;   /* vpre[i]: the first row of line i (a hidden line takes none), vpre[wn]: all rows */
    const ExDoc *wrap_doc; unsigned long wrap_ver; float wrap_w; int wrap_px; uint32_t wrap_font; unsigned long wrap_fgen; ExEditorMode wrap_mode;   /* wrap_fgen: the font generation the rows were measured for (W7: a family of any role changed) */
    size_t wrap_caret;
    unsigned long wrap_sig;      /* the document version and the selections the caret line's rows were last measured for */
    float avgw;                  /* an average character width, for lines not measured yet */
    size_t last_rows;            /* the rows at the last measure (for the owner that sizes the editor to its text) */
};

static void wrap_free_all(struct ExEditor *e);
static void sync_goal(struct ExEditor *e, size_t n);
static void word_bounds(struct ExEditor *e, size_t off, size_t *a, size_t *b);

/* ---- clipboard default ---- */

static char *os_get(void *u) { (void)u; return ex_clipboard_get_text(); }
static void os_set(void *u, const char *t) { (void)u; ex_clipboard_set_text(t); }
static int os_has(void *u) { (void)u; return ex_clipboard_has_paste(); }

ExEditor *ex_editor_create(ExDoc *doc) {
    ExEditor *e = calloc(1, sizeof *e);
    if (!e) return NULL;
    e->doc = doc;
    e->size = 16.0f;
    e->line_pct = 150;
    e->clip.get = os_get;
    e->clip.set = os_set;
    e->clip.has = os_has;
    e->fold_headings = e->fold_lists = 1;
    e->fmt.use_tabs = 1;
    e->fmt.indent_width = 4;
    return e;
}

static void clear_cache(ExEditor *e) {
    int i;
    for (i = 0; i < CACHE_LINES; i++)
        if (e->cache[i].valid) { free(e->cache[i].text); ex_shaped_free(&e->cache[i].sh); e->cache[i].valid = 0; }
    for (i = 0; i < LAYOUT_CACHE; i++) if (e->lc[i].l) { ll_free(e->lc[i].l); e->lc[i].l = NULL; }      /* nobody is using a layout when the font, the mode or the document is changed */
    for (i = 0; i < WRAP_CACHE; i++) { free(e->wc[i].start); free(e->wc[i].x); memset(&e->wc[i], 0, sizeof e->wc[i]); }
}

static void blocks_free(ExEditor *e);
static void pe_close(ExEditor *e);
static void pinfo_free(ExEditor *e);
static void geometry(ExEditor *e, ExRenderer *r);
static int sb_geom(ExEditor *e, ExRenderer *r, float *x, float *y, float *w, float *h, float *range_px, float *track);
static int blocks_sync(ExEditor *e);
#define TABLE_FOOT 1.6f                      /* the room under a drawn table for its Add row strip, in em (spreadsheet-like tables) */
static size_t blocks_hidden(const ExEditor *e, size_t (*tmp)[2], size_t n);
void ex_editor_free(ExEditor *e) {
    if (!e) return;
    ex_md_free(e->md);
    pe_close(e); pinfo_free(e);
    clear_cache(e);
    ex_folds_free(&e->folds);
    free(e->folded);
    free(e->hid);
    blocks_free(e);
    free(e->nseg); free(e->vpre); free(e->est);
    free(e->hl);
    free(e->goal);
    free(e);
}

ExDoc *ex_editor_doc(ExEditor *e) { return e->doc; }
void ex_editor_set_readonly(ExEditor *e, int readonly) {
    readonly = readonly != 0;
    if (e->readonly != readonly) {                                          /* the Add row of the properties is there for a note that can be edited */
        size_t k;
        pe_close(e);
        for (k = 0; k < BVIEWS; k++) if (e->bv[k].v && e->bv[k].kind == BK_PROPS) { if (e->bcap == e->bv[k].v) e->bcap = NULL; ex_readingview_free(e->bv[k].v); e->bv[k].v = NULL; }
    }
    e->readonly = readonly;
}
int ex_editor_readonly(const ExEditor *e) { return e->readonly; }
void ex_editor_set_doc(ExEditor *e, ExDoc *doc) {
    pe_close(e); pinfo_free(e);
    e->md_valid = 0;
    e->blk_valid = 0; e->nblk = 0; e->blk_sig = 0;
    e->folds_valid = 0;
    e->nfolded = 0;
    e->nhid = 0;
    clear_cache(e);
    e->doc = doc;
    wrap_free_all(e);
    e->scroll_y = 0;
    e->composition[0] = 0;
    e->last_vertical = 0;
    free(e->goal);
    e->goal = NULL;
    e->ngoal = 0;
}
void ex_editor_set_clipboard(ExEditor *e, const ExClipboard *cb) { e->clip = *cb; }
int ex_editor_can_paste(ExEditor *e) { return !e->clip.has || e->clip.has(e->clip.user); }
void ex_editor_set_html_paste(ExEditor *e, char *(*fn)(void *user), void *user) { e->html_fn = fn; e->html_user = user; }
void ex_editor_set_paste_hook(ExEditor *e, int (*fn)(void *user), void *user) { e->paste_hook = fn; e->paste_user = user; }

void ex_editor_set_font(ExEditor *e, ExFont *font, float size, int line_height_pct) {
    if (e->font != font || e->size != size) clear_cache(e);
    e->font = font;
    e->size = size;
    e->line_pct = line_height_pct > 50 ? line_height_pct : 150;
}

void ex_editor_set_viewport(ExEditor *e, float x, float y, float w, float h) { e->vx = x; e->vy = y; e->vw = w; e->vh = h; }
void ex_editor_set_head(ExEditor *e, float px) { e->head = px > 0 ? px : 0; }
/* The scroll position in the text's own coordinates: negative while the header is still in view. */
static float ts(const ExEditor *e) { return e->scroll_y - e->head; }
float ex_editor_scroll_y(const ExEditor *e) { return e->scroll_y; }


/* ---- lines ---- */

static const ExBuffer *buf(const ExEditor *e) { return ex_doc_buffer(e->doc); }

static size_t line_count(const ExEditor *e) { return ex_buffer_line_count(buf(e)); }

/* Byte range of a line without its line break. */
static void line_range(const ExEditor *e, size_t line, size_t *start, size_t *end, size_t *next) {
    size_t s = ex_buffer_line_start(buf(e), line), n = ex_buffer_line_start(buf(e), line + 1), en = n;
    if (line + 1 < line_count(e) && en > s) en--; /* the '\n' */
    *start = s; *end = en; *next = n;
}

static char *line_text(const ExEditor *e, size_t line, size_t *len) {
    size_t s, en, n;
    char *t;
    line_range(e, line, &s, &en, &n);
    t = malloc(en - s + 1);
    if (!t) return NULL;
    *len = ex_buffer_read(buf(e), s, t, en - s);
    t[*len] = 0;
    return t;
}

static int line_px(const ExEditor *e, ExRenderer *r) { return ex_px(r, e->size); }
static int gutter_px(ExRenderer *r) { return ex_px(r, 14); }                  /* room for the fold marker */
static int pad_px(ExRenderer *r) { return gutter_px(r) + ex_px(r, 14); }      /* from the left edge to the text */
static int pad_right_px(ExRenderer *r) { return ex_px(r, 24); }              /* from the text to the right edge: a line never runs into the edge of the pane */

int ex_editor_text_inset(ExRenderer *r) { return pad_px(r); }
/* The room left of the text: the fold marker, the line numbers when they are on (as wide as the biggest number needs), and a margin. */
static int numbers_px(const ExEditor *e, ExRenderer *r) {
    size_t n = line_count(e);
    int digits = 2;
    if (!e->line_numbers || !e->font || e->mode == EX_EDITOR_PLAIN) return 0;
    while (n >= 100) { digits++; n /= 10; }
    return (int)ceilf((float)digits * ex_text_measure(r, e->font, e->size, "0", 1)) + ex_px(r, 10);
}
static int pad_e(const ExEditor *e, ExRenderer *r) { return e->tight ? ex_px(r, 7) : pad_px(r) + numbers_px(e, r); }
int ex_editor_numbers_inset(ExEditor *e, ExRenderer *r) { return numbers_px(e, r); }
void ex_editor_set_week_start(ExEditor *e, int weekday) {
    weekday = ((weekday % 7) + 7) % 7;
    if (e->week_start == weekday) return;
    e->week_start = weekday;
    if (e->pe.cal) ex_calendar_set_week_start(e->pe.cal, weekday);
}
void ex_editor_set_display(ExEditor *e, int line_numbers, int indent_guides) {
    line_numbers = line_numbers != 0; indent_guides = indent_guides != 0;
    if (e->line_numbers == line_numbers && e->indent_guides == indent_guides) return;
    e->line_numbers = line_numbers; e->indent_guides = indent_guides;
}

static int line_height_px(const ExEditor *e, ExRenderer *r) {
    ExFontMetrics m;
    int lh;
    if (ex_font_metrics(e->font, line_px(e, r), &m)) return 20;
    lh = (line_px(e, r) * e->line_pct + 50) / 100;                 /* a percent of the text size (150: one and a half times), as in a style sheet; never less than the font's own line */
    return lh < m.line_height ? m.line_height : lh;
}

/* The shaped line, cached by text. Returns NULL on failure. */
static const ExShaped *shaped(ExEditor *e, ExRenderer *r, const char *text, size_t len) {
    int px = line_px(e, r), i, victim = 0;
    unsigned long oldest = (unsigned long)-1;
    CachedLine *c;
    e->tick++;
    for (i = 0; i < CACHE_LINES; i++) {
        CachedLine *l = &e->cache[i];
        if (l->valid && l->len == len && l->px == px && l->font == ex_font_id(e->font) && memcmp(l->text, text, len) == 0) {
            l->used = e->tick;
            return &l->sh;
        }
        if (!l->valid) { victim = i; oldest = 0; }
        else if (l->used < oldest) { oldest = l->used; victim = i; }
    }
    c = &e->cache[victim];
    if (c->valid) { free(c->text); ex_shaped_free(&c->sh); c->valid = 0; }
    c->text = malloc(len + 1);
    if (!c->text) return NULL;
    memcpy(c->text, text, len);
    c->text[len] = 0;
    c->len = len;
    c->px = px;
    c->font = ex_font_id(e->font);
    if (ex_shape(ex_renderer_fonts(r), e->font, px, text, len, &c->sh) < 0) { free(c->text); return NULL; }
    c->valid = 1;
    c->used = e->tick;
    return &c->sh;
}

/* ---- Markdown tokens and line layouts (source mode and live preview) ---- */

/* Brings the tokens up to date with the document: the edits since the last call become one edit for the
 * incremental update (or the whole text is tokenized when the log does not reach back far enough). */
static void ensure_md(ExEditor *e) {
    ExDocEdit edits[EX_DOC_EDIT_LOG];
    int n;
    char *text;
    size_t len = 0, lo_off = 0, hi_old = 0, hi_new = 0, i;
    unsigned long version;
    if (e->mode == EX_EDITOR_PLAIN) return;
    version = ex_doc_version(e->doc);
    if (e->md && e->md_valid && e->md_doc == e->doc && e->md_version == version) return;
    text = ex_buffer_text(buf(e), &len);
    if (!text) return;
    if (!e->md) e->md = ex_md_create();
    n = (e->md && e->md_valid && e->md_doc == e->doc) ? ex_doc_edits_since(e->doc, e->md_version, edits, EX_DOC_EDIT_LOG) : -1;
    if (n > 0) {
        for (i = 0; i < (size_t)n; i++) {                       /* combine the edits into one that covers them all */
            size_t o = edits[i].offset, rm = edits[i].removed, ins = edits[i].inserted;
            if (i == 0) { lo_off = o; hi_old = o + rm; hi_new = o + ins; }
            else {
                size_t nlo = o < lo_off ? o : lo_off, cur_end = o + rm, nhi = cur_end > hi_new ? cur_end : hi_new;
                hi_old += nhi - hi_new;
                lo_off = nlo;
                hi_new = nhi - rm + ins;
            }
        }
        {   ExMdRange rg = ex_md_update(e->md, text, len, lo_off, hi_old - lo_off, hi_new - lo_off);
            if (!e->md_chg) { e->md_chg = 1; e->md_chg_lo = rg.start; e->md_chg_hi = rg.end; }
            else { if (rg.start < e->md_chg_lo) e->md_chg_lo = rg.start; if (rg.end > e->md_chg_hi) e->md_chg_hi = rg.end; }
        }
    } else if (n == 0) {
        /* nothing changed in the text */
    } else {
        ex_md_tokenize(e->md, text, len);
        e->md_chg = 1; e->md_chg_lo = 0; e->md_chg_hi = len;
    }
    free(text);
    e->md_doc = e->doc;
    e->md_version = version;
    e->md_valid = 1;
}

/* A number that changes when any selection does (all of them: the syntax of a callout or a list item shows when a caret is anywhere in it). */
static unsigned long sel_sig(const ExEditor *e) {
    size_t n = ex_doc_sel_count(e->doc), i;
    unsigned long h = 1469598103934665603ul ^ (unsigned long)n;
    for (i = 0; i < n; i++) {
        ExSel s = ex_doc_sel(e->doc, i);
        h = (h ^ (unsigned long)s.anchor) * 1099511628211ul;
        h = (h ^ (unsigned long)s.head) * 1099511628211ul;
    }
    return h;
}

/* The layout of one line, or NULL in plain mode. The layout is shared (the cache owns it): give it back with layout_done, never ll_free. */
static LLine *layout_of(ExEditor *e, ExRenderer *r, size_t line, size_t *ls_out, size_t *le_out) {
    LEnv env;
    size_t len, s, en, n, i, victim = 0;
    char *t;
    LLine *l;
    unsigned long ver, sig = 0, fgen;
    float scale;
    uint32_t fid;
    int use_cache;
    LCEntry *slot;
    if (e->mode == EX_EDITOR_PLAIN || !e->font) return NULL;
    ensure_md(e);
    ver = ex_doc_version(e->doc);
    use_cache = ex_doc_sel_count(e->doc) <= 64;                                  /* a great many cursors: not worth keying on */
    scale = ex_renderer_scale(r); fid = ex_font_id(e->font); fgen = ex_fontlib_generation(ex_renderer_fonts(r));
    if (use_cache) {
        sig = sel_sig(e);
        for (i = 0; i < LAYOUT_CACHE; i++) {
            LCEntry *c = &e->lc[i];
            if (c->l && c->line == line && c->ver == ver && c->doc == e->doc && c->size == e->size && c->scale == scale && c->mode == (int)e->mode && c->font == fid && c->fontgen == fgen
                && (c->sel == sig || ll_same_selections(c->l, e->doc))) {        /* other selections that answer the layout's questions the same way give the same layout */
                c->sel = sig;
                c->used = ++e->lc_tick;
                c->l->refs++;
                e->stats.layout_hits++;
                if (ls_out) *ls_out = c->ls;
                if (le_out) *le_out = c->le;
                return c->l;
            }
        }
    }
    t = line_text(e, line, &len);
    if (!t) return NULL;
    line_range(e, line, &s, &en, &n);
    env.r = r; env.size = e->size; env.live = e->mode == EX_EDITOR_LIVE; env.md = e->md; env.doc = e->doc; env.line = t; env.ls = s; env.le = en;
    l = ll_build(&env);
    free(t);              /* the runs point into the text: keep a copy that lives as long as the layout */
    if (l) e->stats.layouts_built++;
    if (ls_out) *ls_out = s;
    if (le_out) *le_out = en;
    if (!l || !use_cache) return l;
    slot = NULL;                                                                 /* an empty place, else the one used longest ago that nobody is using */
    for (i = 0; i < LAYOUT_CACHE; i++) {
        if (!e->lc[i].l) { slot = &e->lc[i]; break; }
        if (e->lc[i].l->refs == 0 && (!slot || e->lc[i].used < e->lc[victim].used)) { slot = &e->lc[i]; victim = i; }
    }
    if (!slot) return l;                                                         /* all of them are in use: this one is the caller's own */
    if (slot->l) ll_free(slot->l);
    slot->l = l; slot->line = line; slot->ls = s; slot->le = en; slot->doc = e->doc; slot->ver = ver; slot->sel = sig; slot->size = e->size; slot->scale = scale;
    slot->mode = (int)e->mode; slot->font = fid; slot->fontgen = fgen; slot->used = ++e->lc_tick;
    l->cached = 1; l->refs = 1;
    return l;
}

static void layout_done(LLine *l) {
    if (!l) return;
    if (l->cached) { if (l->refs > 0) l->refs--; }
    else ll_free(l);
}


/* ---- folding ---- */

static long find_folded(const ExEditor *e, size_t hs) {
    size_t i;
    for (i = 0; i < e->nfolded; i++) if (e->folded[i] == hs) return (long)i;
    return -1;
}

static void add_folded(ExEditor *e, size_t hs) {
    if (find_folded(e, hs) >= 0) return;
    if (e->nfolded == e->capfolded) {
        size_t nc = e->capfolded ? e->capfolded * 2 : 16;
        size_t *p = realloc(e->folded, nc * sizeof *p);
        if (!p) return;
        e->folded = p;
        e->capfolded = nc;
    }
    e->folded[e->nfolded++] = hs;
}

static void remove_folded(ExEditor *e, size_t i) { e->folded[i] = e->folded[--e->nfolded]; }

static int cmp_hid(const void *x, const void *y) {
    const size_t *a = x, *b = y;
    return a[0] < b[0] ? -1 : a[0] > b[0] ? 1 : 0;
}

/* The hidden line ranges (sorted, not overlapping) from the folded regions. */
static void rebuild_hidden(ExEditor *e) {
    size_t i, n = 0;
    e->vpre_ok = 0;
    size_t (*tmp)[2] = malloc((e->nfolded + e->nblk + 1) * sizeof *tmp);
    free(e->hid);
    e->hid = NULL;
    e->nhid = 0;
    if (!tmp) return;
    for (i = 0; i < e->nfolded; i++) {
        long k = ex_folds_find_hs(&e->folds, e->folded[i]);
        if (k < 0) continue;
        tmp[n][0] = e->folds.r[k].first;
        tmp[n][1] = e->folds.r[k].last;
        n++;
    }
    n = blocks_hidden(e, tmp, n);                                           /* the lines of the blocks that are drawn */
    if (n > 1) qsort(tmp, n, sizeof *tmp, cmp_hid);
    e->hid = malloc((n ? n : 1) * sizeof *e->hid);
    if (e->hid) {
        for (i = 0; i < n; i++) {
            if (e->nhid && tmp[i][0] <= e->hid[e->nhid - 1].last + 1) {       /* merge nested and touching ranges */
                if (tmp[i][1] > e->hid[e->nhid - 1].last) e->hid[e->nhid - 1].last = tmp[i][1];
            } else {
                e->hid[e->nhid].first = tmp[i][0];
                e->hid[e->nhid].last = tmp[i][1];
                e->nhid++;
            }
        }
    }
    free(tmp);
}

static int line_hidden(const ExEditor *e, size_t line) {
    size_t i;
    for (i = 0; i < e->nhid; i++) {
        if (line < e->hid[i].first) return 0;
        if (line <= e->hid[i].last) return 1;
    }
    return 0;
}

/* The screen row of a line: the lines before it minus the hidden ones (a hidden line has the row of its header). */
static size_t row_of_line(const ExEditor *e, size_t line) {
    size_t i, hidden = 0;
    for (i = 0; i < e->nhid; i++) {
        if (e->hid[i].last < line) hidden += e->hid[i].last - e->hid[i].first + 1;
        else if (e->hid[i].first <= line) return e->hid[i].first - 1 - hidden;
        else break;
    }
    return line - hidden;
}

static size_t line_of_row(const ExEditor *e, size_t row) {
    size_t i, line = row;
    for (i = 0; i < e->nhid; i++) {
        if (line >= e->hid[i].first) line += e->hid[i].last - e->hid[i].first + 1;
        else break;
    }
    return line;
}

static size_t row_count(const ExEditor *e) {
    size_t i, nl = line_count(e);
    for (i = 0; i < e->nhid; i++) nl -= e->hid[i].last - e->hid[i].first + 1;
    return nl;
}

/* Brings the folds up to date with the text: the folded offsets follow the edits, only regions that still exist
 * stay folded, and a caret inside hidden text opens the fold that hides it. */
static void fold_sync(ExEditor *e) {
    unsigned long version;
    size_t i;
    int changed = 0, blk_changed;
    blk_changed = blocks_sync(e);
    if (e->mode == EX_EDITOR_PLAIN || (!e->fold_headings && !e->fold_lists)) {
        if (e->nfolded || e->folds.n || blk_changed || (e->nhid && !e->nblk)) { e->nfolded = 0; rebuild_hidden(e); e->folds.n = 0; e->folds_valid = 0; }
        return;
    }
    ensure_md(e);
    version = ex_doc_version(e->doc);
    if (e->folds_valid && e->folds_version == version && e->md_valid) { changed = blk_changed; goto reveal; }
    if (e->nfolded && e->folded_version != version) {                      /* move the folded offsets along with the edits */
        ExDocEdit edits[EX_DOC_EDIT_LOG];
        int n = ex_doc_edits_since(e->doc, e->folded_version, edits, EX_DOC_EDIT_LOG);
        if (n < 0) e->nfolded = 0;
        else {
            int k;
            for (k = 0; k < n; k++)
                for (i = 0; i < e->nfolded; i++) {
                    size_t p = e->folded[i], o = edits[k].offset, rm = edits[k].removed, ins = edits[k].inserted;
                    if (p <= o) continue;
                    e->folded[i] = p >= o + rm ? p - rm + ins : o;
                }
        }
    }
    e->folded_version = version;
    ex_folds_compute(&e->folds, e->md, buf(e), e->fold_headings, e->fold_lists);
    e->folds_version = version;
    e->folds_valid = 1;
    for (i = 0; i < e->nfolded;) {                                         /* only regions that still exist stay folded */
        if (ex_folds_find_hs(&e->folds, e->folded[i]) < 0) { remove_folded(e, i); continue; }
        i++;
    }
    changed = 1;
reveal:
    if (changed) rebuild_hidden(e);
    {
        size_t k, ns = ex_doc_sel_count(e->doc);
        int opened = 0;
        for (k = 0; k < ns && e->nhid; k++) {
            ExSel s = ex_doc_sel(e->doc, k);
            size_t line;
            if (s.anchor != s.head) continue;
            line = ex_buffer_line_of_offset(buf(e), s.head);
            if (!line_hidden(e, line)) continue;
            for (i = 0; i < e->nfolded;) {
                long f = ex_folds_find_hs(&e->folds, e->folded[i]);
                if (f >= 0 && e->folds.r[f].first <= line && line <= e->folds.r[f].last) { remove_folded(e, i); opened = 1; continue; }
                i++;
            }
        }
        if (opened) rebuild_hidden(e);
    }
}

/* Where a caret goes that would land in hidden text: back to the end of the header (moving left) or on to the next shown line. */
static size_t skip_hidden(ExEditor *e, size_t off, int dir) {
    size_t line, i;
    if (!e->nhid) return off;
    line = ex_buffer_line_of_offset(buf(e), off);
    for (i = 0; i < e->nhid; i++) {
        if (line < e->hid[i].first) break;
        if (line <= e->hid[i].last) {
            if (dir > 0) {
                size_t nl = e->hid[i].last + 1;
                return nl < line_count(e) ? ex_buffer_line_start(buf(e), nl) : ex_buffer_size(buf(e));
            } else {
                size_t st, en, nx;
                line_range(e, e->hid[i].first - 1, &st, &en, &nx);
                return en;
            }
        }
    }
    return off;
}

void ex_editor_set_folding(ExEditor *e, int headings, int lists) {
    headings = headings != 0;
    lists = lists != 0;
    if (e->fold_headings == headings && e->fold_lists == lists) return;
    e->fold_headings = headings;
    e->fold_lists = lists;
    e->folds_valid = 0;
}

/* If the primary caret is in text that is now hidden, it moves to the end of the header line. */
static void pull_caret_out(ExEditor *e) {
    ExSel s = ex_doc_sel(e->doc, ex_doc_primary(e->doc));
    size_t line = ex_buffer_line_of_offset(buf(e), s.head);
    if (line_hidden(e, line)) ex_doc_set_caret(e->doc, skip_hidden(e, s.head, -1));
}

void ex_editor_fold(ExEditor *e, ExFoldCmd cmd) {
    size_t i, maxd = 0, mind = (size_t)-1;
    fold_sync(e);
    if (e->mode == EX_EDITOR_PLAIN) return;
    switch (cmd) {
    case EX_FOLD_ALL:
        for (i = 0; i < e->folds.n; i++) add_folded(e, e->folds.r[i].hs);
        break;
    case EX_FOLD_UNFOLD_ALL:
        e->nfolded = 0;
        break;
    case EX_FOLD_MORE: {                                  /* fold the deepest regions that are shown and still open */
        for (i = 0; i < e->folds.n; i++) {
            const ExFoldRange *f = &e->folds.r[i];
            if (line_hidden(e, f->hdr) || find_folded(e, f->hs) >= 0) continue;
            if (f->depth >= maxd) maxd = f->depth;
        }
        for (i = 0; i < e->folds.n; i++) {
            const ExFoldRange *f = &e->folds.r[i];
            if (line_hidden(e, f->hdr) || find_folded(e, f->hs) >= 0) continue;
            if (f->depth == maxd) add_folded(e, f->hs);
        }
        break;
    }
    case EX_FOLD_LESS: {                                  /* open the shallowest folded regions */
        for (i = 0; i < e->nfolded; i++) {
            long k = ex_folds_find_hs(&e->folds, e->folded[i]);
            if (k >= 0 && e->folds.r[k].depth < mind) mind = e->folds.r[k].depth;
        }
        for (i = 0; i < e->nfolded;) {
            long k = ex_folds_find_hs(&e->folds, e->folded[i]);
            if (k >= 0 && e->folds.r[k].depth == mind) { remove_folded(e, i); continue; }
            i++;
        }
        break;
    }
    case EX_FOLD_TOGGLE_LINE: {
        ExSel p = ex_doc_sel(e->doc, ex_doc_primary(e->doc));
        size_t line = ex_buffer_line_of_offset(buf(e), p.head);
        long k = ex_folds_find_hdr(&e->folds, line);
        if (k < 0) {                                       /* not on a header: the innermost region around the line */
            for (i = 0; i < e->folds.n; i++)
                if (e->folds.r[i].hdr < line && line <= e->folds.r[i].last) k = (long)i;
        }
        if (k >= 0) {
            long f = find_folded(e, e->folds.r[k].hs);
            if (f >= 0) remove_folded(e, (size_t)f); else add_folded(e, e->folds.r[k].hs);
        }
        break;
    }
    }
    rebuild_hidden(e);
    pull_caret_out(e);
}

size_t ex_editor_fold_count(ExEditor *e) { fold_sync(e); return e->nfolded; }
size_t ex_editor_region_count(ExEditor *e) { fold_sync(e); return e->folds.n; }

long ex_editor_folded_lines(ExEditor *e, size_t *out, size_t cap) {
    size_t k, n = 0;
    fold_sync(e);
    if (e->mode == EX_EDITOR_PLAIN || (!e->fold_headings && !e->fold_lists)) return -1;
    for (k = 0; k < e->folds.n; k++) {                                          /* the regions are ordered by header line */
        if (find_folded(e, e->folds.r[k].hs) < 0) continue;
        if (out && n < cap) out[n] = e->folds.r[k].hdr;
        n++;
    }
    return (long)n;
}

size_t ex_editor_set_folded_lines(ExEditor *e, const size_t *lines, size_t n) {
    size_t i, done = 0;
    fold_sync(e);
    if (e->mode == EX_EDITOR_PLAIN || (!e->fold_headings && !e->fold_lists)) return 0;
    e->nfolded = 0;
    for (i = 0; i < n; i++) {
        long k = ex_folds_find_hdr(&e->folds, lines[i]);
        if (k < 0) continue;
        if (find_folded(e, e->folds.r[k].hs) < 0) { add_folded(e, e->folds.r[k].hs); done++; }
    }
    rebuild_hidden(e);
    pull_caret_out(e);
    return done;
}
static uint32_t line_key(const ExEditor *e, size_t line) {
    size_t s, en, n, i;
    uint32_t h = 2166136261u;
    char tmp[256];
    if (line >= line_count(e)) return 0;
    line_range(e, line, &s, &en, &n);
    while (en > s) {                                                             /* no trailing blanks or carriage return */
        char c;
        ex_buffer_read(buf(e), en - 1, &c, 1);
        if (c != ' ' && c != '\t' && c != '\r') break;
        en--;
    }
    while (s < en) {
        size_t k = ex_buffer_read(buf(e), s, tmp, en - s < sizeof tmp ? en - s : sizeof tmp);
        if (!k) break;
        for (i = 0; i < k; i++) h = (h ^ (unsigned char)tmp[i]) * 16777619u;
        s += k;
    }
    return h ? h : 1;
}

void ex_editor_line_keys(ExEditor *e, const size_t *lines, uint32_t *keys, size_t n) {
    size_t i;
    for (i = 0; i < n; i++) keys[i] = e ? line_key(e, lines[i]) : 0;
}

size_t ex_editor_set_folded_lines_keyed(ExEditor *e, const size_t *lines, const uint32_t *keys, size_t n) {
    size_t i, done = 0, *want;
    uint32_t *hk = NULL;
    if (!keys) return ex_editor_set_folded_lines(e, lines, n);
    fold_sync(e);
    if (e->mode == EX_EDITOR_PLAIN || (!e->fold_headings && !e->fold_lists)) return 0;
    want = malloc((n ? n : 1) * sizeof *want);
    if (!want) return ex_editor_set_folded_lines(e, lines, n);
    for (i = 0; i < n; i++) {
        long k = ex_folds_find_hdr(&e->folds, lines[i]), best = -1;
        size_t j;
        want[i] = lines[i];
        if (!keys[i] || (k >= 0 && line_key(e, lines[i]) == keys[i])) continue;    /* the header is where it was */
        if (!hk) {                                                                 /* the keys of every header, once */
            hk = malloc((e->folds.n ? e->folds.n : 1) * sizeof *hk);
            if (!hk) break;
            for (j = 0; j < e->folds.n; j++) hk[j] = line_key(e, e->folds.r[j].hdr);
        }
        for (j = 0; j < e->folds.n; j++) {
            size_t d, bd;
            if (hk[j] != keys[i]) continue;
            if (best < 0) { best = (long)j; continue; }
            d = e->folds.r[j].hdr > lines[i] ? e->folds.r[j].hdr - lines[i] : lines[i] - e->folds.r[j].hdr;
            bd = e->folds.r[best].hdr > lines[i] ? e->folds.r[best].hdr - lines[i] : lines[i] - e->folds.r[best].hdr;
            if (d < bd) best = (long)j;
        }
        if (best >= 0) want[i] = e->folds.r[best].hdr;                             /* moved: found by its text */
    }
    free(hk);
    done = ex_editor_set_folded_lines(e, want, n);
    free(want);
    return done;
}

int ex_editor_line_hidden(ExEditor *e, size_t line) { fold_sync(e); return line_hidden(e, line); }
size_t ex_editor_row_count(ExEditor *e) { fold_sync(e); return row_count(e); }
size_t ex_editor_row_of_line(ExEditor *e, size_t line) { fold_sync(e); return row_of_line(e, line); }
int ex_editor_toggle_fold_at_line(ExEditor *e, size_t line) {
    long k;
    fold_sync(e);
    k = ex_folds_find_hdr(&e->folds, line);
    if (k < 0) return 0;
    {
        long f = find_folded(e, e->folds.r[k].hs);
        if (f >= 0) remove_folded(e, (size_t)f); else add_folded(e, e->folds.r[k].hs);
    }
    rebuild_hidden(e);
    pull_caret_out(e);
    return 1;
}

static float x_of(ExEditor *e, ExRenderer *r, size_t line, size_t offset) {
    size_t len, s, en, n;
    char *t;
    if (e->mode != EX_EDITOR_PLAIN) {
        LLine *l = layout_of(e, r, line, &s, &en);
        float x = 0;
        if (l) { if (offset < s) offset = s; if (offset > en) offset = en; x = ll_x_of(l, offset); layout_done(l); }
        return x;
    }
    t = line_text(e, line, &len);
    float x = 0.0f;
    const ExShaped *sh;
    line_range(e, line, &s, &en, &n);
    if (offset < s) offset = s;
    if (offset > en) offset = en;
    if (t && (sh = shaped(e, r, t, len)) != NULL) x = ex_shaped_x_for_offset(sh, offset - s, len);
    free(t);
    return x;
}

static size_t offset_at_x(ExEditor *e, ExRenderer *r, size_t line, float x) {
    size_t len, s, en, n, off = 0;
    char *t;
    if (e->mode != EX_EDITOR_PLAIN) {
        LLine *l = layout_of(e, r, line, &s, &en);
        size_t o = s;
        if (l) { o = ll_offset_at(l, x, s, en); layout_done(l); }
        return o;
    }
    t = line_text(e, line, &len);
    const ExShaped *sh;
    line_range(e, line, &s, &en, &n);
    if (t && (sh = shaped(e, r, t, len)) != NULL) off = ex_shaped_offset_for_x(sh, x, len);
    free(t);
    return s + off;
}

/* ---- selections and movement ---- */

static size_t lo(ExSel s) { return s.anchor < s.head ? s.anchor : s.head; }
static size_t hi(ExSel s) { return s.anchor < s.head ? s.head : s.anchor; }

static size_t next_boundary(ExEditor *e, size_t off) {
    size_t line = ex_buffer_line_of_offset(buf(e), off), s, en, n, len;
    char *t;
    size_t r;
    line_range(e, line, &s, &en, &n);
    if (off >= en) return off < ex_buffer_size(buf(e)) ? n : off; /* over the line break */
    t = line_text(e, line, &len);
    if (!t) return off;
    r = s + ex_grapheme_next(t, len, off - s);
    free(t);
    return r;
}

static size_t prev_boundary(ExEditor *e, size_t off) {
    size_t line, s, en, n, len;
    char *t;
    size_t r;
    if (off == 0) return 0;
    line = ex_buffer_line_of_offset(buf(e), off);
    line_range(e, line, &s, &en, &n);
    if (off == s) { /* at a line start: step back over the previous line's break */
        size_t ps, pe, pn;
        line_range(e, line - 1, &ps, &pe, &pn);
        return pe;
    }
    t = line_text(e, line, &len);
    if (!t) return off;
    r = s + ex_grapheme_prev(t, len, off - s);
    free(t);
    return r;
}

static int is_word_cp(uint32_t cp) {
    hb_unicode_general_category_t c = hb_unicode_general_category(hb_unicode_funcs_get_default(), cp);
    return cp == '_' || (c >= HB_UNICODE_GENERAL_CATEGORY_LOWERCASE_LETTER && c <= HB_UNICODE_GENERAL_CATEGORY_UPPERCASE_LETTER) ||
           c == HB_UNICODE_GENERAL_CATEGORY_DECIMAL_NUMBER || c == HB_UNICODE_GENERAL_CATEGORY_NON_SPACING_MARK ||
           c == HB_UNICODE_GENERAL_CATEGORY_SPACING_MARK;
}

/* Word boundaries within a line's text: dir > 0 forward, < 0 backward. */
static size_t word_move(ExEditor *e, size_t off, int dir) {
    size_t size = ex_buffer_size(buf(e));
    int seen_word = 0;
    for (;;) {
        size_t nb = dir > 0 ? next_boundary(e, off) : prev_boundary(e, off);
        char tmp[8];
        size_t from = dir > 0 ? off : nb, got, used = 0;
        uint32_t cp;
        if (nb == off) return off;
        got = ex_buffer_read(buf(e), from, tmp, sizeof tmp);
        cp = got ? ex_utf8_decode(tmp, got, &used) : ' ';
        if (cp == '\n') { if (seen_word) return off; off = nb; if (dir > 0) return off; continue; }
        if (is_word_cp(cp)) seen_word = 1;
        else if (seen_word) return off;
        off = nb;
        if (off == 0 || off >= size) { if (seen_word || dir < 0 || off >= size) return off; }
    }
}

/* ---- soft wrap ----
 * A line is laid out once, as a single long row (live preview or plain). Wrapping cuts that row into segments at blanks (or at a
 * cluster when there is no blank) so that each fits the viewport; a segment is drawn by sliding the row to its start and clipping,
 * so carets, selections and clicks use the line's own x positions minus the x where the segment starts. Rows are numbered from the
 * top: a line is first row vpre[line], and takes nseg[line] rows. Lines far from the screen are only estimated until they are
 * measured (the view keeps its place when they are). */

typedef struct WrapLine { size_t *start; float *x; size_t n, cap; } WrapLine;   /* segment starts (offsets) and their x in the row */

static int wrap_active(const ExEditor *e) { return e->wrap && e->vw > 0.0f && e->font != NULL; }

static float wrap_avail(const ExEditor *e, ExRenderer *r) {
    float a = e->vw - (float)pad_e(e, r) - (float)(e->tight ? ex_px(r, 7) : pad_right_px(r)), lo = 1.0f;       /* down to one character a row: a segment always takes at least one cluster (wrap_line) */
    return a < lo ? lo : a;
}

float ex_editor_text_room(const ExEditor *e, ExRenderer *r) { return e && e->vw > 0.0f ? wrap_avail(e, r) : 0.0f; }

typedef struct Geom { LLine *ll; const ExShaped *sh; char *t; size_t s, en, len; } Geom;

static int geom_open(ExEditor *e, ExRenderer *r, size_t line, Geom *g) {
    size_t nx;
    memset(g, 0, sizeof *g);
    line_range(e, line, &g->s, &g->en, &nx);
    g->t = line_text(e, line, &g->len);
    if (!g->t) return -1;
    if (e->mode != EX_EDITOR_PLAIN) g->ll = layout_of(e, r, line, NULL, NULL);
    else g->sh = shaped(e, r, g->t, g->len);
    if (!g->ll && !g->sh) { free(g->t); g->t = NULL; return -1; }
    return 0;
}
static void geom_close(Geom *g) { layout_done(g->ll); free(g->t); }
static float geom_x(const Geom *g, size_t off) {
    if (off < g->s) off = g->s;
    if (off > g->en) off = g->en;
    return g->ll ? ll_x_of(g->ll, off) : ex_shaped_x_for_offset(g->sh, off - g->s, g->len);
}
static size_t geom_off(const Geom *g, float x) {
    return g->ll ? ll_offset_at(g->ll, x, g->s, g->en) : g->s + ex_shaped_offset_for_x(g->sh, x, g->len);
}

static void wl_free(WrapLine *w) { free(w->start); free(w->x); memset(w, 0, sizeof *w); }
static int wl_push(WrapLine *w, size_t s, float x) {
    if (w->n == w->cap) {
        size_t nc = w->cap ? w->cap * 2 : 4, *a = realloc(w->start, nc * sizeof *a);
        float *b;
        if (!a) return -1;
        w->start = a;
        b = realloc(w->x, nc * sizeof *b);
        if (!b) return -1;
        w->x = b; w->cap = nc;
    }
    w->start[w->n] = s; w->x[w->n] = x; w->n++;
    return 0;
}

/* The segments of one line. Always at least one (the whole line when wrapping is off). */
static void wrap_line(ExEditor *e, ExRenderer *r, size_t line, WrapLine *w) {
    Geom g;
    float avail, x0 = 0.0f, hang = 0.0f;
    size_t cur, guard;
    memset(w, 0, sizeof *w);
    e->stats.wrap_lines++;
    if (!wrap_active(e) || geom_open(e, r, line, &g) != 0) { size_t st, en, nx; line_range(e, line, &st, &en, &nx); wl_push(w, st, 0.0f); return; }
    avail = wrap_avail(e, r);
    if (g.ll) {   /* the same layout and width give the same rows */
        int i;
        for (i = 0; i < WRAP_CACHE; i++) {
            WCEntry *c = &e->wc[i];
            if (c->n && c->lid == g.ll->id && c->line == line && c->avail == avail) {
                w->start = malloc(c->n * sizeof *w->start); w->x = malloc(c->n * sizeof *w->x);
                if (!w->start || !w->x) { wl_free(w); break; }
                memcpy(w->start, c->start, c->n * sizeof *w->start); memcpy(w->x, c->x, c->n * sizeof *w->x);
                w->n = w->cap = c->n;
                c->used = ++e->wc_tick;
                e->stats.wrap_hits++;
                geom_close(&g);
                return;
            }
        }
    }
    cur = g.s;
    {   /* the rows after the first of a quote or a list item hang under its text */
        size_t pl = ex_line_hang_prefix(g.t, g.len);
        hang = pl ? geom_x(&g, g.s + pl) : 0.0f;
        if (hang > avail * 0.5f) hang = 0.0f;
    }
    wl_push(w, cur, 0.0f);
    for (guard = 0; guard < 200000; guard++) {
        float row_avail = cur > g.s ? avail - hang : avail, limit = x0 + row_avail;
        size_t o, b, k;
        if (geom_x(&g, g.en) <= limit + 0.5f) break;
        o = geom_off(&g, limit);
        b = o > g.en ? g.en : o;
        k = b;
        while (k > cur && g.t[k - 1 - g.s] != ' ' && g.t[k - 1 - g.s] != '\t') k--;
        if (k > cur) b = k;                                           /* after the last blank that fits */
        else while (b > cur + 1 && geom_x(&g, b) - x0 > row_avail + 0.5f) b = g.s + ex_grapheme_prev(g.t, g.len, b - g.s);   /* no blank: the last cluster that fits */
        if (b >= g.en) b = g.s + ex_grapheme_prev(g.t, g.len, g.en - g.s);
        if (b <= cur) b = g.s + ex_grapheme_next(g.t, g.len, cur - g.s);
        if (b >= g.en || b <= cur) break;
        if (wl_push(w, b, geom_x(&g, b) - hang) != 0) break;                    /* the row is drawn hang to the right of the edge */
        cur = b;
        x0 = geom_x(&g, b);
    }
    if (g.ll && w->n) {   /* kept in the place used longest ago */
        int i, v = 0;
        WCEntry *c;
        for (i = 1; i < WRAP_CACHE; i++) if (e->wc[i].used < e->wc[v].used) v = i;
        c = &e->wc[v];
        free(c->start); free(c->x);
        c->start = malloc(w->n * sizeof *c->start); c->x = malloc(w->n * sizeof *c->x);
        if (c->start && c->x) {
            memcpy(c->start, w->start, w->n * sizeof *c->start); memcpy(c->x, w->x, w->n * sizeof *c->x);
            c->n = w->n; c->lid = g.ll->id; c->line = line; c->avail = avail; c->used = ++e->wc_tick;
        } else { free(c->start); free(c->x); memset(c, 0, sizeof *c); }
    }
    geom_close(&g);
}

static size_t est_rows(const ExEditor *e, size_t line) {
    size_t s = ex_buffer_line_start(buf(e), line), n = ex_buffer_line_start(buf(e), line + 1), len = n > s ? n - s : 0, rows;
    float w = (float)len * e->avgw * 1.04f;
    rows = (size_t)ceilf(w / (e->wrap_w > 1.0f ? e->wrap_w : 1.0f));
    return rows < 1 ? 1 : rows;
}

static void wrap_free_all(ExEditor *e) { free(e->nseg); free(e->vpre); free(e->est); e->nseg = NULL; e->vpre = NULL; e->est = NULL; e->wn = 0; e->vpre_ok = 0; }

static void wrap_reset(ExEditor *e, size_t n) {
    free(e->nseg); free(e->vpre); free(e->est);
    e->nseg = calloc(n + 1, sizeof *e->nseg);
    e->vpre = calloc(n + 2, sizeof *e->vpre);
    e->est = calloc(n + 1, sizeof *e->est);
    e->wn = e->nseg && e->vpre && e->est ? n : 0;
    e->vpre_ok = 0;
}

static void wrap_prefix(ExEditor *e) {
    size_t i, j = 0, acc = 0;
    e->stats.prefix_runs++;
    for (i = 0; i < e->wn; i++) {
        int hidden;
        e->vpre[i] = acc;
        while (j < e->nhid && e->hid[j].last < i) j++;
        hidden = j < e->nhid && e->hid[j].first <= i;
        if (hidden) continue;
        if (e->nseg[i]) acc += e->nseg[i];
        else {
            if (!e->est[i]) { e->est[i] = (uint32_t)est_rows(e, i); e->stats.estimates++; }     /* worked out once for a line, not at every call */
            acc += e->est[i];
        }
    }
    e->vpre[e->wn] = acc;
    e->vpre_ok = 1;
}

/* The lines changed by the edits since the last look: the rows of the lines after them stay as they were. */
static void wrap_remap(ExEditor *e, size_t n, unsigned long ver) {
    ExDocEdit edits[EX_DOC_EDIT_LOG];
    int k = ex_doc_edits_since(e->doc, e->wrap_ver, edits, EX_DOC_EDIT_LOG);
    size_t i, lo_off = 0, hi_old = 0, hi_new = 0, old_n = e->wn, size = ex_buffer_size(buf(e)), l0, l1_new, l1_old, tail;
    uint32_t *fresh, *fresh_est;
    if (k == 0) return;
    if (k < 0 || old_n == 0) { wrap_reset(e, n); return; }
    for (i = 0; i < (size_t)k; i++) {
        size_t o = edits[i].offset, rm = edits[i].removed, ins = edits[i].inserted;
        if (i == 0) { lo_off = o; hi_old = o + rm; hi_new = o + ins; }
        else {
            size_t nlo = o < lo_off ? o : lo_off, cur_end = o + rm, nhi = cur_end > hi_new ? cur_end : hi_new;
            hi_old += nhi - hi_new;
            lo_off = nlo;
            hi_new = nhi - rm + ins;
        }
    }
    (void)hi_old;
    l0 = ex_buffer_line_of_offset(buf(e), lo_off > size ? size : lo_off);
    l1_new = ex_buffer_line_of_offset(buf(e), hi_new > size ? size : hi_new);
    {   /* the same lines in the old numbering: the tail after them is unchanged */
        long lo_old = (long)l1_new + (long)old_n - (long)n;
        if (l1_new + 1 > n || lo_old < (long)l0 || lo_old >= (long)old_n) { wrap_reset(e, n); return; }
        l1_old = (size_t)lo_old;
    }
    tail = n - (l1_new + 1);
    if (tail != old_n - (l1_old + 1)) { wrap_reset(e, n); return; }
    fresh = calloc(n + 1, sizeof *fresh);
    fresh_est = calloc(n + 1, sizeof *fresh_est);
    if (!fresh || !fresh_est) { free(fresh); free(fresh_est); wrap_reset(e, n); return; }
    memcpy(fresh, e->nseg, l0 * sizeof *fresh);                                  /* before: as they were; l0..l1_new: measured again */
    memcpy(fresh + l1_new + 1, e->nseg + l1_old + 1, tail * sizeof *fresh);
    memcpy(fresh_est, e->est, l0 * sizeof *fresh_est);                           /* the estimates of the lines that did not change stay too */
    memcpy(fresh_est + l1_new + 1, e->est + l1_old + 1, tail * sizeof *fresh_est);
    free(e->nseg);
    e->nseg = fresh;
    free(e->est);
    e->est = fresh_est;
    free(e->vpre);
    e->vpre = calloc(n + 2, sizeof *e->vpre);
    e->wn = e->vpre ? n : 0;
    e->vpre_ok = 0;
    (void)ver;
}

/* A heading of levels 1 to 3 in live preview takes one more row, above its text: its letters are taller than a row and want air above them, as a heading has in a style
 * sheet. The rows of a line are then `line_pre` blank rows and then its segments. */
static int head_cb(const ExMdSpan *sp, void *user) { if (sp->kind == EX_MD_HEADING) { *(int *)user = sp->level; return 1; } return 0; }
/* The rows of air a line has in live preview: `*pre` above its first segment (headings 1 to 3) and `*gap` above each later segment (headings 1 and 2: their letters are
 * 32 and 25.6 px at 16 px text and a row is 24 px, so the second row of a wrapped heading at a pitch of one row collided with the first or touched it: ISSUES 89. The
 * rows are whole, so the pitch is two rows, 1.5 and 1.9 times the letters; heading 3, at 21.9 px, keeps one). */
static void line_air(ExEditor *e, size_t line, size_t *pre, size_t *gap) {
    size_t ls, le;
    int level = 0;
    *pre = *gap = 0;
    if (e->mode != EX_EDITOR_LIVE || !wrap_active(e) || !e->heading_air || line >= line_count(e)) return;
    ensure_md(e);
    if (!e->md || !e->md_valid) return;
    ls = ex_buffer_line_start(buf(e), line);
    le = line + 1 < line_count(e) ? ex_buffer_line_start(buf(e), line + 1) : ex_buffer_size(buf(e));
    ex_md_visit(e->md, ls, le > ls ? le - 1 : ls, head_cb, &level);
    if (level >= 1 && level <= 3) *pre = 1;
    if (level == 1 || level == 2) *gap = 1;
}
/* The rows a line takes when it has n segments: the air above the first, the segments, and the air above each later one. */
static size_t line_rows(ExEditor *e, size_t line, size_t n) { size_t pre, gap; line_air(e, line, &pre, &gap); return pre + n + (n > 1 ? (n - 1) * gap : 0); }
/* The row, counted from the top of the line, that shows segment `seg`. */
static size_t seg_row(ExEditor *e, size_t line, size_t seg) { size_t pre, gap; line_air(e, line, &pre, &gap); return pre + seg * (1 + gap); }

static size_t vrow_total(ExEditor *e) { return wrap_active(e) && e->vpre ? e->vpre[e->wn] : row_count(e); }
static size_t vrow_of_line(ExEditor *e, size_t line) { return wrap_active(e) && e->vpre && line <= e->wn ? e->vpre[line] : row_of_line(e, line); }

/* The line that has the row, and which of its rows it is (counting the blank row above a heading). */
static size_t line_of_vrow_raw(ExEditor *e, size_t vrow, size_t *seg) {
    size_t lo, hi, total;
    if (!wrap_active(e) || !e->vpre || e->wn == 0) { if (seg) *seg = 0; return line_of_row(e, vrow); }
    total = e->vpre[e->wn];
    if (total == 0) { if (seg) *seg = 0; return 0; }
    if (vrow >= total) vrow = total - 1;
    lo = 0; hi = e->wn;                                  /* the first line whose rows end after vrow */
    while (lo + 1 < hi) { size_t mid = (lo + hi) / 2; if (e->vpre[mid] <= vrow) lo = mid; else hi = mid; }
    while (lo + 1 < e->wn && e->vpre[lo + 1] <= vrow) lo++;       /* skip the hidden lines that share the number */
    if (seg) *seg = vrow - e->vpre[lo];
    return lo;
}
/* The line that has the row, and which of its segments the row shows (the blank row above a heading shows its first). */
static size_t line_of_vrow(ExEditor *e, size_t vrow, size_t *seg) {
    size_t row_in, line = line_of_vrow_raw(e, vrow, &row_in), pre, gap;
    if (!seg) return line;
    line_air(e, line, &pre, &gap);
    *seg = row_in > pre ? (row_in - pre + gap) / (1 + gap) : 0;           /* a blank row above a segment belongs to that segment */
    return line;
}
/* Is this row the blank one above a heading? */
static int vrow_is_air(ExEditor *e, size_t vrow) {
    size_t row_in, line, pre, gap;
    if (!e->heading_air || !wrap_active(e) || !e->vpre) return 0;
    line = line_of_vrow_raw(e, vrow, &row_in);
    line_air(e, line, &pre, &gap);
    return row_in < pre || (gap && (row_in - pre) % (1 + gap) != 0);
}

static int is_mermaid_word(const char *p) {
    static const char w[] = "mermaid";
    size_t k;
    for (k = 0; w[k]; k++) if ((p[k] | 0x20) != w[k]) return 0;
    return p[k] == 0 || p[k] == ' ' || p[k] == '\t' || p[k] == '\r' || p[k] == '\n';
}
/* ---- rendered blocks (live preview) ---- */

static uint32_t fnv(uint32_t h, const char *p, size_t n) { size_t i; for (i = 0; i < n; i++) { h ^= (unsigned char)p[i]; h *= 16777619u; } return h; }

static void blocks_free(ExEditor *e) {
    size_t i;
    e->bcap = NULL;
    for (i = 0; i < BVIEWS; i++) if (e->bv[i].v) { ex_readingview_free(e->bv[i].v); e->bv[i].v = NULL; }
    free(e->blk); e->blk = NULL; e->nblk = e->capblk = 0;
}

/* The text of a block's lines, without the line break after the last. malloc'ed. */
static char *blk_slice(const ExEditor *e, const Blk *b, size_t *len) {
    size_t s = ex_buffer_line_start(buf(e), b->first), en = b->last + 1 < line_count(e) ? ex_buffer_line_start(buf(e), b->last + 1) : ex_buffer_size(buf(e)), n;
    char *t;
    if (en > s && b->last + 1 < line_count(e)) en--;
    n = en > s ? en - s : 0;
    t = malloc(n + 1);
    if (!t) return NULL;
    n = ex_buffer_read(buf(e), s, t, n);
    while (n > 0 && t[n - 1] == '\r') n--;
    t[n] = 0;
    if (len) *len = n;
    return t;
}

typedef struct BCol { ExEditor *e; } BCol;
static int blk_push(ExEditor *e, size_t first, size_t last, int kind) {
    Blk *b;
    if (e->nblk && first <= e->blk[e->nblk - 1].last) return 0;               /* inside the one before */
    if (e->nblk == e->capblk) {
        size_t nc = e->capblk ? e->capblk * 2 : 16;
        Blk *nb = realloc(e->blk, nc * sizeof *nb);
        if (!nb) return -1;
        e->blk = nb; e->capblk = nc;
    }
    b = &e->blk[e->nblk++];
    b->first = first; b->last = last; b->kind = kind; b->hash = 0; b->shown = 1;
    return 0;
}

static int blk_cb(const ExMdSpan *sp, void *user) {
    ExEditor *e = user;
    int kind = 0;
    size_t first, last, end;
    switch (sp->kind) {
    case EX_MD_TABLE: kind = BK_TABLE; break;
    case EX_MD_MATH_BLOCK: kind = BK_MATH; break;
    case EX_MD_CODE_BLOCK: kind = BK_MERMAID; break;
    case EX_MD_FRONTMATTER: if (e->props_mode != 2) kind = BK_PROPS; break;     /* source: the YAML as text */
    case EX_MD_EMBED: case EX_MD_IMAGE: if (sp->parent_kind == EX_MD_PARAGRAPH) kind = BK_IMAGE; break;
    default: return 0;
    }
    if (!kind) return 0;
    end = sp->end > sp->start ? sp->end - 1 : sp->end;
    first = ex_buffer_line_of_offset(buf(e), sp->start);
    last = ex_buffer_line_of_offset(buf(e), end);
    if (kind == BK_IMAGE) {                                                  /* the picture is the whole line */
        size_t ls = ex_buffer_line_start(buf(e), first), le = first + 1 < line_count(e) ? ex_buffer_line_start(buf(e), first + 1) - 1 : ex_buffer_size(buf(e)), a, z;
        char c;
        if (last != first) return 0;
        a = ls; z = le;
        while (a < sp->start && ex_buffer_read(buf(e), a, &c, 1) == 1 && (c == ' ' || c == '\t')) a++;
        while (z > sp->end && ex_buffer_read(buf(e), z - 1, &c, 1) == 1 && (c == ' ' || c == '\t' || c == '\r')) z--;
        if (a != sp->start || z != sp->end) return 0;
    }
    if (kind == BK_MERMAID) {                                                /* only a fence whose language is mermaid, with its closing fence */
        char ln[96];
        size_t n, i = 0, ls = ex_buffer_line_start(buf(e), first);
        n = ex_buffer_read(buf(e), ls, ln, sizeof ln - 1);
        ln[n] = 0;
        while (ln[i] == ' ') i++;
        while (ln[i] == '`' || ln[i] == '~') i++;
        while (ln[i] == ' ') i++;
        if (last <= first || !is_mermaid_word(ln + i)) return 0;
    }
    return blk_push(e, first, last, kind) < 0 ? 1 : 0;
}

static void blocks_collect(ExEditor *e) {
    size_t i;
    e->nblk = 0;
    ex_md_visit(e->md, 0, ex_buffer_size(buf(e)), blk_cb, e);
    for (i = 0; i < e->nblk; i++) {                                           /* what each block says, to find its picture again */
        size_t n = 0;
        char *t = blk_slice(e, &e->blk[i], &n);
        uint32_t h = 2166136261u;
        if (t) { h = fnv(h, t, n); free(t); }
        e->blk[i].hash = h ^ (uint32_t)e->blk[i].kind * 2654435761u;
    }
}

static size_t line_of_off(const ExEditor *e, size_t off) { return ex_buffer_line_of_offset(buf(e), off); }

/* A block shows its source while a caret or the end of a selection is in it. The first line of the properties does not count (a note opens with the caret there), unless the properties are hidden. */
static void table_snap(ExEditor *e, size_t bi);
static int find_block(const ExEditor *e, size_t line);
static int table_edit_block(ExEditor *e);
static int blk_revealed(const ExEditor *e, const Blk *b) {
    size_t k, ns = ex_doc_sel_count(e->doc), from = b->first + ((b->kind == BK_PROPS && e->props_mode == 0) ? 1 : 0);
    for (k = 0; k < ns; k++) {
        ExSel s = ex_doc_sel(e->doc, k);
        size_t a = line_of_off(e, lo(s)), z = line_of_off(e, hi(s));
        if ((a >= from && a <= b->last) || (z >= from && z <= b->last)) return 1;
    }
    return 0;
}

/* Brings the blocks up to date with the text and the carets. Returns 1 when the set of hidden lines is not what it was. */
static int blocks_sync(ExEditor *e) {
    int changed = 0, edit_bi;
    size_t i;
    unsigned long sig = 2166136261u;
    unsigned long version;
    if (!(e->blocks_on && e->mode == EX_EDITOR_LIVE && wrap_active(e))) {
        if (e->nblk) { e->nblk = 0; e->blk_valid = 0; e->blk_sig = 0; return 1; }
        return 0;
    }
    ensure_md(e);
    if (!e->md || !e->md_valid) return 0;
    version = ex_doc_version(e->doc);
    int rebuilt = 0;
    if (!e->blk_valid || e->blk_version != version) { blocks_collect(e); e->blk_version = version; e->blk_valid = 1; changed = 1; rebuilt = 1; }
    if (e->nblk && ex_doc_sel_count(e->doc) == 1) {                          /* a caret on a table's row but not in a cell goes to the nearest cell (W5) */
        int cb = find_block(e, line_of_off(e, ex_doc_sel(e->doc, 0).head));
        if (cb >= 0 && e->blk[cb].kind == BK_TABLE) table_snap(e, (size_t)cb);
    }
    edit_bi = e->nblk ? table_edit_block(e) : -1;                             /* the table whose cell has the caret stays drawn (W5) */
    for (i = 0; i < e->nblk; i++) {
        int now = (int)i == edit_bi ? 1 : !blk_revealed(e, &e->blk[i]);
        if (!rebuilt && e->blk[i].shown && !now && e->nseg && e->blk[i].first < e->wn) { e->nseg[e->blk[i].first] = 0; e->vpre_ok = 0; }   /* the caret came in: its own rows again */
        e->blk[i].shown = now;
        sig = (sig ^ (unsigned long)(e->blk[i].shown + 2 * (int)(e->blk[i].first + 1))) * 16777619ul;
    }
    sig ^= (unsigned long)e->props_mode << 7 ^ e->nblk;
    if (sig != e->blk_sig) { e->blk_sig = sig; changed = 1; }
    return changed;
}

/* The line ranges the drawn blocks hide: everything after the first line, and all of hidden properties. */
static size_t blocks_hidden(const ExEditor *e, size_t (*tmp)[2], size_t n) {
    size_t i;
    for (i = 0; i < e->nblk; i++) {
        const Blk *b = &e->blk[i];
        size_t from;
        if (!b->shown) continue;
        from = (b->kind == BK_PROPS && e->props_mode == 1) ? b->first : b->first + 1;
        if (from > b->last) continue;
        tmp[n][0] = from; tmp[n][1] = b->last; n++;
    }
    return n;
}

static int blk_index_of_first(const ExEditor *e, size_t line) {
    size_t lo_i = 0, hi_i = e->nblk;
    while (lo_i < hi_i) {
        size_t mid = (lo_i + hi_i) / 2;
        if (e->blk[mid].first < line) lo_i = mid + 1; else hi_i = mid;
    }
    return lo_i < e->nblk && e->blk[lo_i].first == line ? (int)lo_i : -1;
}
/* A drawn block that starts on this line, or -1. */
static int blk_drawn_at(const ExEditor *e, size_t line) {
    int i;
    if (!e->nblk) return -1;
    i = blk_index_of_first(e, line);
    if (i < 0 || !e->blk[i].shown) return -1;
    if (e->blk[i].kind == BK_PROPS && e->props_mode == 1) return -1;           /* hidden properties take no row at all */
    return i;
}


static void bview_link(ExRSpanKind kind, const char *target, void *user) { ExEditor *e = user; if (e->blink) e->blink((int)kind, target, e->blink_user); }

#define PE_ADD_ROW "+\xC2\xA0" "Add\xC2\xA0" "property"        /* non-breaking blanks: the label is one word, so its column is never narrower than it */
static int pinfo_get(ExEditor *e, size_t bi);
/* The picture of a block: found by what the block says, made when it is needed (at most BVIEWS are kept). */
static BView *bview_get(ExEditor *e, size_t i) {
    const Blk *b = &e->blk[i];
    size_t k, oldest = 0, n = 0;
    char *t, *conv = NULL;
    BView *bv;
    for (k = 0; k < BVIEWS; k++) if (e->bv[k].v && e->bv[k].hash == b->hash && e->bv[k].kind == b->kind) { e->bv[k].used = ++e->btick; return &e->bv[k]; }
    for (k = 0; k < BVIEWS; k++) {
        if (!e->bv[k].v) { oldest = k; break; }
        if (e->bv[k].used < e->bv[oldest].used) oldest = k;
    }
    bv = &e->bv[oldest];
    if (bv->v) { if (e->bcap == bv->v) e->bcap = NULL; ex_readingview_free(bv->v); bv->v = NULL; }
    t = blk_slice(e, b, &n);
    if (!t) return NULL;
    if (b->kind == BK_PROPS) {
        conv = ex_props_table_markdown(t, n, &n, NULL); free(t); t = conv; if (!t) return NULL;
        if (!e->readonly && pinfo_get(e, i) > 0) {                          /* the last row: a click on it adds a property (W6b) */
            char *more = realloc(t, n + sizeof "| " PE_ADD_ROW " |  |\n");
            if (more) { t = more; n += (size_t)sprintf(t + n, "| " PE_ADD_ROW " |  |\n"); }
        }
    }
    bv->v = ex_readingview_create(t, n);
    free(t);
    if (!bv->v) return NULL;
    ex_readingview_set_inline(bv->v);
    if (b->kind == BK_TABLE && !e->readonly) ex_readingview_set_table_foot(bv->v, TABLE_FOOT);   /* room for the Add row strip */
    ex_readingview_set_link_handler(bv->v, bview_link, e);
    if (e->have_media) ex_readingview_set_media(bv->v, &e->bmedia);
    bv->hash = b->hash; bv->kind = b->kind; bv->h = 0; bv->used = ++e->btick;
    return bv;
}

/* Rows a drawn block takes: its height and a little air, or, until it is measured, a guess from the lines it has. */
static uint32_t blk_rows(const ExEditor *e, const BView *bv, size_t i, int lh) {
    const Blk *b = &e->blk[i];
    if (bv && bv->h > 0) return (uint32_t)ceilf((bv->h + (float)lh * 0.3f) / (float)lh);
    return (uint32_t)(b->last - b->first + 1 > 12 ? 12 : b->last - b->first + 1);
}

/* Sets the rows of every drawn block, and measures (a few a pass) the ones near the window [l0, l1]. Returns how many rows changed. */
static size_t blocks_rows(ExEditor *e, ExRenderer *r, size_t l0, size_t l1, int lh) {
    size_t i, changed = 0, measured = 0;
    float avail = wrap_avail(e, r);
    for (i = 0; i < e->nblk; i++) {
        const Blk *b = &e->blk[i];
        BView *bv = NULL;
        uint32_t rows;
        if (b->first >= e->wn || blk_drawn_at(e, b->first) != (int)i) continue;
        if (b->last >= l0 && b->first <= l1 && measured < 4) {
            bv = bview_get(e, i);
            if (bv) {
                float h = ex_readingview_measure(bv->v, r, avail, e->size);
                if (h != bv->h) { bv->h = h; measured++; }
            }
        } else {
            size_t k;
            for (k = 0; k < BVIEWS; k++) if (e->bv[k].v && e->bv[k].hash == b->hash && e->bv[k].kind == b->kind) { bv = &e->bv[k]; break; }
        }
        rows = blk_rows(e, bv, i, lh);
        if (e->nseg[b->first] != rows) { e->nseg[b->first] = rows; changed++; }
    }
    if (changed) e->vpre_ok = 0;
    return changed;
}

/* Draws the block whose first row is at y (the top of its first row, perhaps above the window). */
static void cell_draw(ExEditor *e, ExRenderer *r, const ExTheme *t, size_t bi, float top, int focused, int blink_on);
static void table_chrome_draw(ExEditor *e, ExRenderer *r, const ExTheme *t, size_t bi);
static void cell_goto(ExEditor *e, size_t line, size_t col, int at_end);
static size_t cells_in_line(ExEditor *e, size_t line);
static void props_draw(ExEditor *e, ExRenderer *r, const ExTheme *t, size_t bi, int blink_on);
static void blocks_draw(ExEditor *e, ExRenderer *r, const ExTheme *t, size_t i, float y, int lh, int focused, int blink_on) {
    BView *bv = bview_get(e, i);
    float x, w, top, bottom, y0, y1;
    if (!bv) return;
    x = e->vx + (float)pad_e(e, r);
    w = wrap_avail(e, r);
    if (bv->h <= 0) bv->h = ex_readingview_measure(bv->v, r, w, e->size);
    top = y; bottom = y + bv->h;
    y0 = top > e->vy ? top : e->vy;
    y1 = bottom < e->vy + e->vh ? bottom : e->vy + e->vh;
    (void)lh;
    if (y1 <= y0) return;
    ex_readingview_set_viewport(bv->v, x, y0, w, y1 - y0);
    ex_readingview_set_scroll(bv->v, y0 - top);
    ex_readingview_draw(bv->v, r, t, e->size);
    if (ex_readingview_math_pending(bv->v) || ex_readingview_diagram_pending(bv->v)) ex_ui_request_frame();   /* the rest of its equations and diagrams come with the next frame */
    ex_set_clip(r, (int)e->vx, (int)e->vy, (int)e->vw, (int)e->vh);
    if (e->blk[i].kind == BK_TABLE) { table_chrome_draw(e, r, t, i); cell_draw(e, r, t, i, top, focused, blink_on); }               /* the cell that has the caret shows its text (W5) */
    else if (e->blk[i].kind == BK_PROPS) props_draw(e, r, t, i, blink_on);                        /* the marks of the properties and the edit box (W6b) */
}

void ex_editor_set_heading_air(ExEditor *e, int on) { on = on != 0; if (e->heading_air != on) { e->heading_air = on; wrap_free_all(e); } }
void ex_editor_set_blocks(ExEditor *e, int on, int properties) {
    on = on != 0; properties = properties < 0 || properties > 2 ? 0 : properties;
    if (e->blocks_on == on && e->props_mode == properties) return;
    e->blocks_on = on; e->props_mode = properties;
    pe_close(e);
    e->blk_valid = 0; e->blk_sig = 0;
    wrap_free_all(e);                                                       /* the rows the blocks gave are gone with them */
}
void ex_editor_set_block_link(ExEditor *e, void (*fn)(int kind, const char *target, void *user), void *user) { e->blink = fn; e->blink_user = user; }

/* The drawn block under a window position (its view, already placed by the last draw), or NULL. */
static ExReadingView *block_view_at(ExEditor *e, ExRenderer *r, float x, float y) {
    int lh = line_height_px(e, r), bi;
    long row;
    size_t line, k;
    (void)x;
    if (!e->nblk || y < e->vy || y >= e->vy + e->vh) return NULL;
    geometry(e, r);
    row = (long)floorf((y - e->vy + ts(e)) / (float)(lh > 0 ? lh : 1));
    if (row < 0 || (size_t)row >= vrow_total(e)) return NULL;
    line = line_of_vrow(e, (size_t)row, NULL);
    bi = blk_drawn_at(e, line);
    if (bi < 0) return NULL;
    for (k = 0; k < BVIEWS; k++) if (e->bv[k].v && e->bv[k].hash == e->blk[bi].hash && e->bv[k].kind == e->blk[bi].kind) return e->bv[k].v;
    return NULL;
}

void ex_editor_set_block_media(ExEditor *e, const ExReadingMedia *m) {
    size_t i;
    if (!m) { e->have_media = 0; return; }
    if (e->have_media && memcmp(&e->bmedia, m, sizeof *m) == 0) return;
    e->bmedia = *m; e->have_media = 1;
    for (i = 0; i < BVIEWS; i++) if (e->bv[i].v) { ex_readingview_set_media(e->bv[i].v, m); e->bv[i].h = 0; }
}
size_t ex_editor_block_count(ExEditor *e) { fold_sync(e); return e->nblk; }
size_t ex_editor_blocks_drawn(ExEditor *e) {
    size_t i, n = 0;
    fold_sync(e);
    for (i = 0; i < e->nblk; i++) if (blk_drawn_at(e, e->blk[i].first) == (int)i) n++;
    return n;
}

/* ---- editing a drawn table (W5; docs/formats.md, "Editing a drawn table") ----
 * While one caret (or one selection inside one cell) is in a cell of a drawn table, the table stays drawn and the cell shows its source: the
 * caret lives in the table's hidden lines, and what is drawn over the picture of the table is the text of the cell. */

typedef struct ECell {
    size_t bi, line, vrow, col, ncols;       /* the block, the source line of the caret's row, its row in the drawn table (0 the header), its cell, the cells of the row */
    ExTableCell c;
    size_t lo, hi;                           /* the selection, both inside the cell */
} ECell;

/* An empty cell has its caret one blank in, so what is typed there is not stuck to the pipe. */
static void cell_norm(ExTableCell *c) {
    if (c->s == c->e) { size_t p = c->from + 1 <= c->to ? c->from + 1 : c->to; c->s = c->e = p; }
}

static int find_block(const ExEditor *e, size_t line) {
    size_t a = 0, z = e->nblk;
    while (a < z) { size_t m = (a + z) / 2; if (e->blk[m].last < line) a = m + 1; else z = m; }
    return a < e->nblk && e->blk[a].first <= line ? (int)a : -1;
}

static BView *bview_find(ExEditor *e, size_t bi) {
    size_t k;
    for (k = 0; k < BVIEWS; k++) if (e->bv[k].v && e->bv[k].hash == e->blk[bi].hash && e->bv[k].kind == e->blk[bi].kind) return &e->bv[k];
    return NULL;
}

/* Every line of the table is a table row, the second is the delimiter row and no other is. Kept for the version of the text. */
static int table_src_ok(ExEditor *e, size_t bi) {
    const Blk *b = &e->blk[bi];
    unsigned long ver = ex_doc_version(e->doc);
    ExTableCell cells[64];
    size_t l, hc = 0;
    int ok = 1;
    if (e->tc_valid && e->tc_first == b->first && e->tc_ver == ver) return e->tc_ok;
    if (b->last < b->first + 1) ok = 0;
    for (l = b->first; ok && l <= b->last; l++) {
        int isd = 0, n = ex_table_row(buf(e), l, cells, 64, &isd);
        if (n < 0) ok = 0;
        else if (l == b->first) { hc = (size_t)n; if (isd) ok = 0; }
        else if (l == b->first + 1) { if (!isd || (size_t)n != hc) ok = 0; }
        else if (isd) ok = 0;
    }
    e->tc_valid = 1; e->tc_first = b->first; e->tc_ver = ver; e->tc_ok = ok;
    return ok;
}

/* The picture and the source agree: as many rows, and in each row as many cells. A picture that is not made or laid out yet is taken on trust. */
static int table_view_ok(ExEditor *e, size_t bi) {
    const Blk *b = &e->blk[bi];
    BView *bv = bview_find(e, bi);
    size_t nc, i, rows = b->last - b->first, l;
    int ok = 1;
    int *per;
    if (!bv || !bv->v) return 1;
    nc = ex_readingview_cell_count(bv->v);
    if (nc == 0) return 1;
    if (e->tv_valid && e->tv_hash == bv->hash && e->tv_nc == nc) return e->tv_ok;
    per = calloc(rows + 1, sizeof *per);
    if (!per) return 0;
    for (i = 0; i < nc; i++) {
        int row, col;
        if (!ex_readingview_cell(bv->v, i, &row, &col, NULL, NULL, NULL, NULL) || row < 0 || (size_t)row >= rows) { ok = 0; break; }
        per[row]++;
    }
    for (l = 0; ok && l < rows; l++) {
        ExTableCell cells[64];
        size_t line = l == 0 ? b->first : b->first + 1 + l;
        int n = ex_table_row(buf(e), line, cells, 64, NULL);
        if (n < 0 || per[l] != n) ok = 0;
    }
    free(per);
    e->tv_valid = 1; e->tv_hash = bv->hash; e->tv_nc = nc; e->tv_ok = ok;
    return ok;
}

/* The cell the caret (or the selection) is in, if the table can be edited where it is drawn. */
static int edit_cell_src(ExEditor *e, ECell *ec) {
    ExSel s;
    size_t lo_, hi_, line, k;
    int bi, n, isd = 0;
    ExTableCell cells[64];
    if (!e->blocks_on || e->mode != EX_EDITOR_LIVE || e->nblk == 0 || ex_doc_sel_count(e->doc) != 1) return 0;
    s = ex_doc_sel(e->doc, 0);
    lo_ = lo(s); hi_ = hi(s);
    line = line_of_off(e, lo_);
    if (line_of_off(e, hi_) != line) return 0;
    bi = find_block(e, line);
    if (bi < 0 || e->blk[bi].kind != BK_TABLE || line == e->blk[bi].first + 1) return 0;
    if (!table_src_ok(e, (size_t)bi)) return 0;
    n = ex_table_row(buf(e), line, cells, 64, &isd);
    if (n <= 0 || isd) return 0;
    for (k = 0; k < (size_t)n; k++) if (cells[k].from <= lo_ && hi_ <= cells[k].to) break;
    if (k == (size_t)n || cells[k].e - cells[k].s > 2000) return 0;
    cell_norm(&cells[k]);
    ec->bi = (size_t)bi; ec->line = line; ec->vrow = line == e->blk[bi].first ? 0 : line - e->blk[bi].first - 1;
    ec->col = k; ec->ncols = (size_t)n; ec->c = cells[k]; ec->lo = lo_; ec->hi = hi_;
    return 1;
}

/* The block of the table whose cell has the caret or the selection, drawn and editable where it is, or -1. */
static int table_edit_block(ExEditor *e) {
    ECell ec;
    return edit_cell_src(e, &ec) && table_view_ok(e, ec.bi) ? (int)ec.bi : -1;
}

/* A caret on a header or body row that is not in any cell (before the first pipe, after the last) goes to the nearest cell. */
static void table_snap(ExEditor *e, size_t bi) {
    ExSel s;
    size_t line, head;
    ExTableCell cells[64];
    int n, isd = 0;
    size_t k;
    if (e->mode != EX_EDITOR_LIVE || ex_doc_sel_count(e->doc) != 1) return;
    s = ex_doc_sel(e->doc, 0);
    if (s.anchor != s.head) return;
    head = s.head;
    line = line_of_off(e, head);
    if (line < e->blk[bi].first || line > e->blk[bi].last || line == e->blk[bi].first + 1 || !table_src_ok(e, bi)) return;
    n = ex_table_row(buf(e), line, cells, 64, &isd);
    if (n <= 0 || isd) return;
    for (k = 0; k < (size_t)n; k++) if (cells[k].from <= head && head <= cells[k].to) return;
    ex_doc_set_caret(e->doc, head < cells[0].from ? cells[0].from : cells[n - 1].to);
}

/* Where the active cell is on the screen and how its text is laid in it. */
typedef struct CellGeom {
    float wx, wy, cw, ch;                    /* the cell, in window pixels */
    float tx, inset;                         /* where the text starts (scrolled), and the room left of it */
    float caret_x, w_total;                  /* the caret and the whole text, from tx */
    char text[2048]; size_t n;               /* the source of the cell */
    ExFont *font;                            /* the font its text is drawn in: bold in the header row, as the table draws it */
} CellGeom;

/* The geometry of the cell (line, col) of block bi; caret_off is the caret's offset in the cell, or (size_t)-1 for a cell that has none (its text starts at the left). */
static int cell_geom(ExEditor *e, ExRenderer *r, size_t bi, size_t line, size_t col, size_t caret_off, CellGeom *g) {
    const Blk *b = &e->blk[bi];
    BView *bv = bview_find(e, bi);
    ExTableCell cells[64];
    size_t i, nc, vrow = line == b->first ? 0 : line - b->first - 1, caret_in;
    int n = ex_table_row(buf(e), line, cells, 64, NULL), lh = line_height_px(e, r);
    float cx = 0, cy = 0, cw = 0, ch = 0, avail, top, x0, em = e->size * ex_renderer_scale(r);
    int found = 0;
    if (n <= 0 || col >= (size_t)n || !bv || !bv->v || b->first >= e->wn) return 0;
    nc = ex_readingview_cell_count(bv->v);
    for (i = 0; i < nc; i++) {
        int row, cl;
        if (ex_readingview_cell(bv->v, i, &row, &cl, &cx, &cy, &cw, &ch) && (size_t)row == vrow && (size_t)cl == col) { found = 1; break; }
    }
    if (!found) return 0;
    top = e->vy + (float)vrow_of_line(e, b->first) * (float)lh - ts(e);
    x0 = e->vx + (float)pad_e(e, r);
    g->wx = x0 + cx; g->wy = top + cy; g->cw = cw; g->ch = ch;
    g->inset = 0.25f * em;
    g->n = cells[col].e - cells[col].s;
    if (g->n >= sizeof g->text) g->n = sizeof g->text - 1;
    g->n = ex_buffer_read(buf(e), cells[col].s, g->text, g->n);
    g->text[g->n] = 0;
    g->font = line == b->first ? ex_font_role(ex_renderer_fonts(r), EX_FONT_ROLE_TEXT, 1, 0) : NULL;
    if (!g->font) g->font = e->font;
    g->w_total = ex_text_measure(r, g->font, e->size, g->text, g->n);
    caret_in = caret_off == (size_t)-1 ? 0 : (caret_off < cells[col].s ? 0 : caret_off - cells[col].s);
    if (caret_in > g->n) caret_in = g->n;
    g->caret_x = ex_text_measure(r, g->font, e->size, g->text, caret_in);
    avail = cw - 2.0f * g->inset;
    {   /* long text scrolls so that the caret stays in view */
        float hs = 0;
        if (caret_off != (size_t)-1 && g->caret_x > avail - 0.5f * em) hs = g->caret_x - (avail - 0.5f * em);
        g->tx = g->wx + g->inset - hs;
        if (caret_off != (size_t)-1) e->cell_hs = hs;
    }
    return 1;
}

static size_t raw_offset_at(ExEditor *e, ExRenderer *r, ExFont *font, const char *t, size_t n, float rel) {
    size_t i = 0;
    float prev = 0;
    if (rel <= 0) return 0;
    while (i < n) {
        size_t j = i + 1;
        float w;
        while (j < n && ((unsigned char)t[j] & 0xC0) == 0x80) j++;
        w = ex_text_measure(r, font, e->size, t, j);
        if (rel < (prev + w) / 2.0f) return i;
        prev = w; i = j;
    }
    return n;
}

static void cell_draw(ExEditor *e, ExRenderer *r, const ExTheme *t, size_t bi, float top, int focused, int blink_on) {
    ECell ec;
    CellGeom g;
    ExFontMetrics m;
    ExColor accent = ex_theme_color(t, EX_COLOR_ACCENT);
    float bw = (float)ex_px(r, 1.5f), y0, y1, ty;
    (void)top;
    if (!edit_cell_src(e, &ec) || ec.bi != bi || !table_view_ok(e, bi)) return;
    if (!cell_geom(e, r, bi, ec.line, ec.col, ec.hi == ec.lo ? ec.lo : ec.hi, &g)) return;
    y0 = g.wy > e->vy ? g.wy : e->vy;
    y1 = g.wy + g.ch < e->vy + e->vh ? g.wy + g.ch : e->vy + e->vh;
    if (y1 <= y0) return;
    ex_set_clip(r, (int)g.wx, (int)y0, (int)g.cw + 1, (int)(y1 - y0));
    ex_fill_rect(r, g.wx, g.wy, g.cw, g.ch, ex_theme_color(t, EX_COLOR_SURFACE));
    if (ec.lo != ec.hi) {                                                  /* the selection, inside the cell */
        size_t a = ec.lo > ec.c.s ? ec.lo - ec.c.s : 0, z = ec.hi > ec.c.s ? ec.hi - ec.c.s : 0;
        float x0, x1;
        if (a > g.n) a = g.n;
        if (z > g.n) z = g.n;
        x0 = ex_text_measure(r, g.font, e->size, g.text, a); x1 = ex_text_measure(r, g.font, e->size, g.text, z);
        ex_fill_rect(r, g.tx + x0, g.wy + (float)ex_px(r, 2), x1 - x0, g.ch - (float)ex_px(r, 4), ex_theme_color(t, EX_COLOR_SELECTION));
    }
    ty = g.wy + g.ch / 2.0f;
    if (ex_text_metrics(r, g.font, e->size, &m) == 0) ty = g.wy + (g.ch - (float)m.line_height) / 2.0f;
    ex_text_draw(r, g.font, e->size, g.tx, ty, g.text, g.n, ex_theme_color(t, EX_COLOR_TEXT));
    if (focused && blink_on) {
        size_t off = ec.hi;                                               /* the caret is at the head of the selection */
        ExSel sl = ex_doc_sel(e->doc, 0);
        float cx;
        off = sl.head;
        { size_t in = off > ec.c.s ? off - ec.c.s : 0; if (in > g.n) in = g.n; cx = g.tx + ex_text_measure(r, g.font, e->size, g.text, in); }
        ex_fill_rect(r, cx, g.wy + (float)ex_px(r, 3), bw, g.ch - (float)ex_px(r, 6), ex_theme_color(t, EX_COLOR_CURSOR));
    }
    ex_fill_rect(r, g.wx, g.wy, g.cw, bw, accent);                          /* the focus ring */
    ex_fill_rect(r, g.wx, g.wy + g.ch - bw, g.cw, bw, accent);
    ex_fill_rect(r, g.wx, g.wy, bw, g.ch, accent);
    ex_fill_rect(r, g.wx + g.cw - bw, g.wy, bw, g.ch, accent);
    ex_set_clip(r, (int)e->vx, (int)e->vy, (int)e->vw, (int)e->vh);
}

/* ---- the table as a spreadsheet: the active row and column, and the strips that add a row and a column ---- */

/* Where a drawn table is in the window (its cells' rectangle, without the strip under it). */
static int table_rect(ExEditor *e, ExRenderer *r, size_t bi, float *tx, float *ty, float *tw, float *th) {
    const Blk *b = &e->blk[bi];
    BView *bv = bview_find(e, bi);
    size_t nc, i;
    float x0 = 1e9f, x1 = 0, y1 = 0, cx, cy, cw, ch;
    if (!bv || !bv->v || b->first >= e->wn) return 0;
    nc = ex_readingview_cell_count(bv->v);
    for (i = 0; i < nc; i++)
        if (ex_readingview_cell(bv->v, i, NULL, NULL, &cx, &cy, &cw, &ch)) { if (cx < x0) x0 = cx; if (cx + cw > x1) x1 = cx + cw; if (cy + ch > y1) y1 = cy + ch; }
    if (!nc || x1 <= x0) return 0;
    *tx = e->vx + (float)pad_e(e, r) + x0;
    *ty = e->vy + (float)vrow_of_line(e, b->first) * (float)line_height_px(e, r) - ts(e);
    *tw = x1 - x0; *th = y1;
    return 1;
}

/* The two strips of the active table: under it (add a row) and right of it (add a column; only when there is room). 1 for each that exists. */
static int table_strips(ExEditor *e, ExRenderer *r, size_t bi, float *rx, float *ry, float *rw, float *rh, float *cx, float *cy, float *cw, float *ch, int *has_col) {
    float tx, ty, tw, th, em = e->size * ex_renderer_scale(r), gap = (float)ex_px(r, 3), foot = TABLE_FOOT * em;
    if (!table_rect(e, r, bi, &tx, &ty, &tw, &th)) return 0;
    *rx = tx; *ry = ty + th + gap; *rw = tw; *rh = foot - 2.0f * gap;
    *cx = tx + tw + gap; *cy = ty; *cw = 1.4f * em; *ch = th;
    *has_col = *cx + *cw <= e->vx + e->vw - (float)pad_e(e, r) + 0.5f * em;
    return 1;
}

static int active_table(ExEditor *e, ECell *ec) { return !e->readonly && edit_cell_src(e, ec) && table_view_ok(e, ec->bi); }

static void strip_draw(ExEditor *e, ExRenderer *r, const ExTheme *t, float x, float y, float w, float h) {
    ExFontMetrics m;
    float pw;
    ExColor bg = ex_theme_color(t, EX_COLOR_SURFACE);
    if (h <= 0 || w <= 0) return;
    ex_fill_round_rect(r, x, y, w, h, (float)ex_px(r, 4), bg);
    pw = ex_text_measure(r, e->font, e->size, "+", 1);
    if (ex_text_metrics(r, e->font, e->size, &m) == 0) ex_text_draw(r, e->font, e->size, x + (w - pw) / 2.0f, y + (h - (float)m.line_height) / 2.0f, "+", 1, ex_theme_color(t, EX_COLOR_TEXT_MUTED));
}

/* Drawn over the table before the active cell: the active cell's row and column lightly tinted, and the strips. */
static void table_chrome_draw(ExEditor *e, ExRenderer *r, const ExTheme *t, size_t bi) {
    ECell ec;
    BView *bv;
    float tx, ty, tw, th, rx, ry, rw, rh, cx, cy, cw, ch;
    int has_col = 0;
    size_t i, nc;
    if (!active_table(e, &ec) || ec.bi != bi || !(bv = bview_find(e, bi)) || !table_rect(e, r, bi, &tx, &ty, &tw, &th)) return;
    {   /* the row and the column of the active cell, as a spreadsheet shows them */
        ExColor tint = ex_theme_color(t, EX_COLOR_SELECTION);
        float x0 = e->vx + (float)pad_e(e, r);
        tint.a = 70;
        nc = ex_readingview_cell_count(bv->v);
        for (i = 0; i < nc; i++) {
            int row, col;
            float x, y, w, h;
            if (!ex_readingview_cell(bv->v, i, &row, &col, &x, &y, &w, &h)) continue;
            if (((size_t)row == ec.vrow) != ((size_t)col == ec.col)) ex_fill_rect(r, x0 + x, ty + y, w, h, tint);
        }
    }
    if (table_strips(e, r, bi, &rx, &ry, &rw, &rh, &cx, &cy, &cw, &ch, &has_col)) {
        strip_draw(e, r, t, rx, ry, rw, rh);
        if (has_col) strip_draw(e, r, t, cx, cy, cw, ch);
    }
}

/* A press on a strip of the active table: a row below the last one, or a column right of the last one, and the caret in its first new cell. */
static int table_chrome_press(ExEditor *e, ExRenderer *r, float x, float y) {
    ECell ec;
    Blk b;
    float rx, ry, rw, rh, cx, cy, cw, ch;
    int has_col = 0;
    if (!active_table(e, &ec) || !table_strips(e, r, ec.bi, &rx, &ry, &rw, &rh, &cx, &cy, &cw, &ch, &has_col)) return 0;
    b = e->blk[ec.bi];
    if (x >= rx && x < rx + rw && y >= ry && y < ry + rh) {
        cell_goto(e, b.last, 0, 1);
        if (ex_doc_table(e->doc, EX_TBL_ROW_BELOW)) cell_goto(e, b.last + 1, 0, 1);
        return 1;
    }
    if (has_col && x >= cx && x < cx + cw && y >= cy && y < cy + ch) {
        size_t n = cells_in_line(e, b.first);
        if (!n) return 1;
        cell_goto(e, b.first, n - 1, 1);
        if (ex_doc_table(e->doc, EX_TBL_COL_RIGHT)) cell_goto(e, b.first, n, 1);
        return 1;
    }
    return 0;
}

/* The source line that is `step` rows from `line` in the table (the delimiter row is passed over), or (size_t)-1 outside it. */
static size_t table_line_step(const Blk *b, size_t line, int step) {
    long l = (long)line + step;
    if (step > 0 && line == b->first) l = (long)b->first + 2;
    if (step < 0 && line == b->first + 2) l = (long)b->first;
    if (l < (long)b->first || l > (long)b->last) return (size_t)-1;
    return (size_t)l;
}

/* The caret goes into the cell (line, col) of the table: to the end of its text, or its start. */
static void cell_goto(ExEditor *e, size_t line, size_t col, int at_end) {
    ExTableCell cells[64];
    int n = ex_table_row(buf(e), line, cells, 64, NULL);
    if (n <= 0) return;
    if (col >= (size_t)n) col = (size_t)n - 1;
    cell_norm(&cells[col]);
    ex_doc_set_caret(e->doc, at_end ? cells[col].e : cells[col].s);
    e->last_vertical = 0;
}

static size_t cells_in_line(ExEditor *e, size_t line) {
    ExTableCell cells[64];
    int n = ex_table_row(buf(e), line, cells, 64, NULL);
    return n > 0 ? (size_t)n : 0;
}

static void cell_delete(ExEditor *e, size_t from, size_t to) {
    ExChange c;
    ExSel after;
    if (to <= from || e->readonly) return;
    c.offset = from; c.remove_len = to - from; c.text = ""; c.text_len = 0;
    after.anchor = after.head = from;
    ex_doc_apply(e->doc, &c, 1, 0, &after, 1);
}

/* The keys of the active cell (see "Editing a drawn table"). Returns 1 if the key was taken. */
static int cell_key(ExEditor *e, ExRenderer *r, ExEditAction act, int extend) {
    ECell ec;
    const Blk *b;
    size_t line, col, t, l2;
    int add = 0;
    if (!e->blocks_on || e->mode != EX_EDITOR_LIVE) return 0;
    fold_sync(e);
    if (!edit_cell_src(e, &ec) || !table_view_ok(e, ec.bi)) return 0;
    b = &e->blk[ec.bi];
    line = ec.line; col = ec.col;
    (void)r;
    switch (act) {
    case EX_ACT_TAB: case EX_ACT_BACKTAB: {
        if (act == EX_ACT_TAB) {
            if (col + 1 < ec.ncols) { cell_goto(e, line, col + 1, 1); return 1; }
            l2 = table_line_step(b, line, 1);
            if (l2 == (size_t)-1) add = 1; else { cell_goto(e, l2, 0, 1); return 1; }
        } else {
            if (col > 0) { cell_goto(e, line, col - 1, 1); return 1; }
            l2 = table_line_step(b, line, -1);
            if (l2 != (size_t)-1) cell_goto(e, l2, cells_in_line(e, l2) - 1, 1);
            return 1;
        }
        break;
    }
    case EX_ACT_NEWLINE:
        l2 = table_line_step(b, line, 1);
        if (l2 == (size_t)-1) add = 1; else { cell_goto(e, l2, col, 1); return 1; }
        break;
    case EX_ACT_DOWN:
        if (extend) return 0;
        l2 = table_line_step(b, line, 1);
        if (l2 != (size_t)-1) cell_goto(e, l2, col, 1);
        else if (b->last + 1 < line_count(e)) { ex_doc_set_caret(e->doc, ex_buffer_line_start(buf(e), b->last + 1)); e->last_vertical = 0; }
        return 1;
    case EX_ACT_UP:
        if (extend) return 0;
        l2 = table_line_step(b, line, -1);
        if (l2 != (size_t)-1) cell_goto(e, l2, col, 1);
        else if (b->first > 0) { size_t st, en, nx; line_range(e, b->first - 1, &st, &en, &nx); ex_doc_set_caret(e->doc, en); e->last_vertical = 0; }
        return 1;
    case EX_ACT_LEFT:
        if (extend || ec.lo != ec.hi || ec.lo > ec.c.s) return 0;
        if (col > 0) { cell_goto(e, line, col - 1, 1); return 1; }
        l2 = table_line_step(b, line, -1);
        if (l2 != (size_t)-1) cell_goto(e, l2, cells_in_line(e, l2) - 1, 1);
        return 1;
    case EX_ACT_RIGHT:
        if (extend || ec.lo != ec.hi || ec.lo < ec.c.e) return 0;
        if (col + 1 < ec.ncols) { cell_goto(e, line, col + 1, 0); return 1; }
        l2 = table_line_step(b, line, 1);
        if (l2 != (size_t)-1) cell_goto(e, l2, 0, 0);
        return 1;
    case EX_ACT_LINE_START:
        if (extend) return 0;
        ex_doc_set_caret(e->doc, ec.c.s); e->last_vertical = 0; return 1;
    case EX_ACT_LINE_END:
        if (extend) return 0;
        ex_doc_set_caret(e->doc, ec.c.e); e->last_vertical = 0; return 1;
    case EX_ACT_DELETE_BACK:
        if (ec.lo != ec.hi) return 0;
        return ec.lo <= ec.c.s;                                            /* at the start of the text: nothing, so the blanks and a pipe are never removed */
    case EX_ACT_DELETE_FORWARD:
        if (ec.lo != ec.hi) return 0;
        return ec.lo >= ec.c.e;
    case EX_ACT_DELETE_WORD_BACK:
        if (ec.lo != ec.hi) return 0;
        t = word_move(e, ec.lo, -1);
        cell_delete(e, t < ec.c.s ? ec.c.s : t, ec.lo);
        return 1;
    case EX_ACT_DELETE_WORD_FORWARD:
        if (ec.lo != ec.hi) return 0;
        t = word_move(e, ec.lo, 1);
        cell_delete(e, ec.lo, t > ec.c.e ? ec.c.e : t);
        return 1;
    case EX_ACT_DELETE_TO_LINE_START: if (ec.lo != ec.hi) return 0; cell_delete(e, ec.c.s, ec.lo); return 1;
    case EX_ACT_DELETE_TO_LINE_END: if (ec.lo != ec.hi) return 0; cell_delete(e, ec.lo, ec.c.e); return 1;
    default: return 0;
    }
    if (add) {                                                             /* past the last row: a new one below, and the caret in it */
        if (e->readonly) return 1;
        ex_doc_set_caret(e->doc, ec.c.e);
        if (ex_doc_table(e->doc, EX_TBL_ROW_BELOW)) cell_goto(e, act == EX_ACT_TAB ? b->last + 1 : b->last + 1, act == EX_ACT_TAB ? 0 : col, 1);
        return 1;
    }
    return 1;
}

/* Text typed or pasted into a cell: a line break is a space and a pipe is an escaped one. malloc'ed, or NULL when it needs no change. */
static char *cell_text(const char *t, size_t len, size_t *out_len) {
    size_t i, extra = 0, w = 0;
    char *o;
    for (i = 0; i < len; i++) if (t[i] == '|') extra++;
    for (i = 0; i < len; i++) if (t[i] == '\n' || t[i] == '\r' || t[i] == '|') break;
    if (i == len) return NULL;
    o = malloc(len + extra + 1);
    if (!o) return NULL;
    for (i = 0; i < len; i++) {
        if (t[i] == '\r') { if (i + 1 < len && t[i + 1] == '\n') continue; o[w++] = ' '; }
        else if (t[i] == '\n') o[w++] = ' ';
        else if (t[i] == '|' && !(w > 0 && o[w - 1] == '\\')) { o[w++] = '\\'; o[w++] = '|'; }
        else o[w++] = t[i];
    }
    o[w] = 0;
    *out_len = w;
    return o;
}

/* A press in a cell of a drawn table puts the caret in it. Returns 1 if the press was taken. */
static int cell_press(ExEditor *e, ExRenderer *r, float x, float y, int clicks) {
    int lh = line_height_px(e, r), bi;
    long row;
    size_t line, k, nc, vrow, col = 0;
    BView *bv;
    const Blk *b;
    int found = 0;
    ECell act;
    if (!e->nblk || y < e->vy || y >= e->vy + e->vh || x < e->vx || x >= e->vx + e->vw) return 0;
    geometry(e, r);
    row = (long)floorf((y - e->vy + ts(e)) / (float)(lh > 0 ? lh : 1));
    if (row < 0 || (size_t)row >= vrow_total(e)) return 0;
    line = line_of_vrow(e, (size_t)row, NULL);
    bi = blk_drawn_at(e, line);
    if (bi < 0 || e->blk[bi].kind != BK_TABLE || !table_src_ok(e, (size_t)bi)) return 0;
    b = &e->blk[bi];
    bv = bview_find(e, (size_t)bi);
    if (!bv || !bv->v || !table_view_ok(e, (size_t)bi)) return 0;
    nc = ex_readingview_cell_count(bv->v);
    {
        float top = e->vy + (float)vrow_of_line(e, b->first) * (float)lh - ts(e), x0 = e->vx + (float)pad_e(e, r);
        for (k = 0; k < nc; k++) {
            int rw, cl;
            float cx, cy, cw, ch;
            if (!ex_readingview_cell(bv->v, k, &rw, &cl, &cx, &cy, &cw, &ch)) continue;
            if (x >= x0 + cx && x < x0 + cx + cw && y >= top + cy && y < top + cy + ch) { vrow = (size_t)rw; col = (size_t)cl; found = 1; break; }
        }
    }
    if (!found) return 0;
    line = vrow == 0 ? b->first : b->first + 1 + vrow;
    {
        CellGeom g;
        ExTableCell cells[64];
        int n = ex_table_row(buf(e), line, cells, 64, &(int){0});
        size_t off, a, z;
        int active = edit_cell_src(e, &act) && act.bi == (size_t)bi && act.line == line && act.col == col;
        if (n <= 0 || col >= (size_t)n || cells[col].e - cells[col].s > 2000) return 0;
        cell_norm(&cells[col]);
        if (!cell_geom(e, r, (size_t)bi, line, col, active ? ex_doc_sel(e->doc, 0).head : (size_t)-1, &g)) return 0;
        if (!active) g.tx = g.wx + g.inset;
        off = cells[col].s + raw_offset_at(e, r, g.font, g.text, g.n, x - g.tx);
        a = z = off;
        if (clicks >= 3) { a = cells[col].s; z = cells[col].e; }
        else if (clicks == 2) {
            size_t ws, we;
            word_bounds(e, off, &ws, &we);
            a = ws < cells[col].s ? cells[col].s : ws; z = we > cells[col].e ? cells[col].e : we;
        }
        {
            ExSel sel;
            sel.anchor = a; sel.head = z;
            ex_doc_set_selections(e->doc, &sel, 1);
        }
        e->cell_drag = 1; e->cell_s = cells[col].s; e->cell_e = cells[col].e; e->cell_anchor = a; e->cell_tx = g.tx; e->cell_font = g.font;
        e->drag_anchor = a; e->dragging = 0;
        sync_goal(e, 1);
        e->last_vertical = 0;
    }
    return 1;
}

static void cell_drag(ExEditor *e, ExRenderer *r, float x) {
    char text[2048];
    size_t n = e->cell_e - e->cell_s, off;
    ExSel sel;
    if (n >= sizeof text) n = sizeof text - 1;
    n = ex_buffer_read(buf(e), e->cell_s, text, n);
    off = e->cell_s + raw_offset_at(e, r, e->cell_font ? e->cell_font : e->font, text, n, x - e->cell_tx);
    sel.anchor = e->cell_anchor; sel.head = off;
    ex_doc_set_selections(e->doc, &sel, 1);
}

/* Is the point inside the cell that is being edited? (Its text is drawn over the picture, so a link under it is not clickable.) */
static int in_active_cell(ExEditor *e, ExRenderer *r, float x, float y) {
    ECell ec;
    CellGeom g;
    if (!edit_cell_src(e, &ec) || !table_view_ok(e, ec.bi)) return 0;
    if (!cell_geom(e, r, ec.bi, ec.line, ec.col, ex_doc_sel(e->doc, 0).head, &g)) return 0;
    return x >= g.wx && x < g.wx + g.cw && y >= g.wy && y < g.wy + g.ch;
}

/* Scrolls the active cell into view. Returns 1 if there is one. */
static int cell_visible(ExEditor *e, ExRenderer *r) {
    ECell ec;
    CellGeom g;
    int lh = line_height_px(e, r);
    float top, bottom, base;
    const Blk *b;
    if (!edit_cell_src(e, &ec) || !table_view_ok(e, ec.bi)) return 0;
    if (!cell_geom(e, r, ec.bi, ec.line, ec.col, ec.hi, &g)) return 0;
    b = &e->blk[ec.bi];
    base = (float)vrow_of_line(e, b->first) * (float)lh;
    top = base + (g.wy - (e->vy + base - ts(e)));                          /* the cell's y in the text's own coordinates */
    bottom = top + g.ch;
    if (top < ts(e)) e->scroll_y = top + e->head;
    else if (bottom > ts(e) + e->vh) e->scroll_y = bottom - e->vh + e->head;
    if (e->scroll_y < 0) e->scroll_y = 0;
    return 1;
}

/* ---- editing the properties where they are drawn (W6b; docs/formats.md, "Editing the properties where they are drawn (W6)") ----
 * The drawn properties are a table of one row for each first-level key and a last row, "Add property". A click in a value cell toggles a checkbox or opens an edit box:
 * a small editor of its own (PLAIN, wrapped) drawn over the cell. Nothing reaches the note until it is committed, and a commit is one ex_doc_apply that changes only the
 * bytes of the one property (ex_prop_text_set / ex_prop_text_remove on the block's text, compared with it for the smallest change). */
static char *pe_dup(const char *s) { size_t n = strlen(s); char *o = malloc(n + 1); if (o) memcpy(o, s, n + 1); return o; }

static void pinfo_free(ExEditor *e) {
    size_t i;
    for (i = 0; i < e->pi_n; i++) { free(e->pi[i].name); free(e->pi[i].value); }
    free(e->pi);
    e->pi = NULL; e->pi_n = 0; e->pi_ok = 0; e->pi_valid = 0;
}

/* How many properties the drawn table of block bi has and what they are, or -1 if it cannot be edited in place: the YAML must be valid and its first-level keys must be the
 * table's rows, in order (the table is made from the same text by another scan, so a key written with quotes, say, makes them differ). Made once for each text of the block. */
static int pinfo_get(ExEditor *e, size_t bi) {
    const Blk *b = &e->blk[bi];
    size_t n = 0, tl = 0, nr = 0, k;
    char *t, *tab = NULL;
    ExExtract *x = NULL;
    if (e->pi_valid && e->pi_hash == b->hash) return e->pi_ok ? (int)e->pi_n : -1;
    pinfo_free(e);
    e->pi_valid = 1; e->pi_hash = b->hash;
    t = blk_slice(e, b, &n);
    if (!t) return -1;
    tab = ex_props_table_markdown(t, n, &tl, &nr);
    x = ex_extract(t, n);
    if (tab && x && x->front_valid && nr > 0 && x->nprops == nr) {
        const char *row = tab;
        int same = 1;
        for (k = 0; k < 2 && *row; k++) { while (*row && *row != '\n') row++; if (*row) row++; }            /* the header and the delimiter row */
        for (k = 0; k < nr && same; k++) {
            const char *nm = row + 2, *end = strstr(nm, " | ");
            size_t nl = strlen(x->props[k].name);
            if (row[0] != '|' || !end || (size_t)(end - nm) != nl || memcmp(nm, x->props[k].name, nl)) same = 0;
            while (*row && *row != '\n') row++;
            if (*row) row++;
        }
        if (same) {
            e->pi = calloc(nr, sizeof *e->pi);
            if (e->pi) {
                for (k = 0; k < nr; k++) {
                    int vt = e->ptype_fn ? e->ptype_fn(e->ptype_user, x->props[k].name) : -1;      /* ui-ok: the vault's type file is a few lines, read once for each text of the properties */
                    const char *v = x->props[k].value ? x->props[k].value : "";
                    e->pi[k].name = pe_dup(x->props[k].name);
                    e->pi[k].value = pe_dup(v);
                    e->pi[k].fixed = vt >= 0;
                    e->pi[k].type = vt >= 0 ? vt : x->props[k].type;
                }
                e->pi_n = nr; e->pi_ok = 1;
            }
        }
    }
    free(t); free(tab);
    if (x) ex_extract_free(x);
    return e->pi_ok ? (int)e->pi_n : -1;
}

/* The drawn block of the properties (fold_sync first), or -1. */
static int pe_block(ExEditor *e) {
    size_t i;
    if (!e->nblk || !e->blocks_on || e->readonly || e->mode != EX_EDITOR_LIVE) return -1;
    for (i = 0; i < e->nblk; i++)
        if (e->blk[i].kind == BK_PROPS && e->blk[i].first < e->wn && blk_drawn_at(e, e->blk[i].first) == (int)i) return (int)i;
    return -1;
}

/* A cell of the properties' table, in window pixels, as the last draw placed it. */
static int pe_cell(ExEditor *e, ExRenderer *r, size_t bi, size_t row, size_t col, float *wx, float *wy, float *cw, float *ch) {
    const Blk *b = &e->blk[bi];
    BView *bv = bview_find(e, bi);
    size_t i, nc;
    int lh = line_height_px(e, r);
    if (!bv || !bv->v || b->first >= e->wn) return 0;
    nc = ex_readingview_cell_count(bv->v);
    for (i = 0; i < nc; i++) {
        int rw, cl;
        float cx, cy, w, h;
        if (ex_readingview_cell(bv->v, i, &rw, &cl, &cx, &cy, &w, &h) && (size_t)rw == row && (size_t)cl == col) {
            float top = e->vy + (float)vrow_of_line(e, b->first) * (float)lh - ts(e);
            *wx = e->vx + (float)pad_e(e, r) + cx; *wy = top + cy; *cw = w; *ch = h;
            return 1;
        }
    }
    return 0;
}

static void pe_close(ExEditor *e) {
    size_t i;
    if (e->pe.fe) ex_editor_free(e->pe.fe);
    if (e->pe.fd) ex_doc_free(e->pe.fd);
    for (i = 0; i < e->pe.nitems; i++) free(e->pe.items[i]);
    free(e->pe.items); free(e->pe.pos);
    ex_calendar_free(e->pe.cal);
    memset(&e->pe, 0, sizeof e->pe);
}

/* Replaces the bytes [s, s + on) of the note, which are `old`, with `nw`, changing only what differs (one undo step; the carets keep their places). */
static void pe_apply(ExEditor *e, size_t s, const char *old, size_t on, const char *nw, size_t nn) {
    size_t p = 0, q = 0, i, ns = ex_doc_sel_count(e->doc);
    ExChange c;
    ExSel *sel;
    while (p < on && p < nn && old[p] == nw[p]) p++;
    while (p > 0 && p < on && ((unsigned char)old[p] & 0xC0) == 0x80) p--;
    while (q < on - p && q < nn - p && old[on - 1 - q] == nw[nn - 1 - q]) q++;
    while (q > 0 && ((unsigned char)old[on - q] & 0xC0) == 0x80) q--;
    c.offset = s + p; c.remove_len = on - p - q; c.text = nw + p; c.text_len = nn - p - q;
    if (c.remove_len == 0 && c.text_len == 0) return;
    sel = malloc((ns ? ns : 1) * sizeof *sel);
    if (!sel) return;
    for (i = 0; i < ns; i++) {
        ExSel a = ex_doc_sel(e->doc, i);
        size_t *f[2] = {&a.anchor, &a.head};
        int k;
        for (k = 0; k < 2; k++) {
            size_t o = *f[k];
            if (o > c.offset + c.remove_len) o = o - c.remove_len + c.text_len;
            else if (o > c.offset) o = c.offset + c.text_len;
            *f[k] = o;
        }
        sel[i] = a;
    }
    ex_doc_apply(e->doc, &c, 1, 0, sel, ns);
    free(sel);
}

/* Does a typed value fit the property's type? (The engine writes what it is given; the box must not turn a number into something that reads as text.) */
static int pe_fits(int type, const char *v) {
    if (!v[0]) return 1;                                                    /* an empty value clears it */
    if (type == EX_PROP_NUMBER || type == EX_PROP_DATE || type == EX_PROP_DATETIME) return ex_prop_type_of_text(v, 0) == type;
    if (type == EX_PROP_CHECKBOX) return !strcmp(v, "true") || !strcmp(v, "false");
    return 1;
}

/* One edit of the block's text: what 0 sets name to value (of type), 1 removes name. A value that does not fit the type is written as text if allow_text, else refused.
 * Returns 1 if the text was changed or was already right, 0 if the edit was refused. */
static int pe_write(ExEditor *e, size_t bi, int what, const char *name, int type, const char *value, int allow_text) {
    const Blk *b = &e->blk[bi];
    size_t n = 0, on = 0, s = ex_buffer_line_start(buf(e), b->first);
    char *t, *out = NULL, *flat = NULL;
    if (what == 0 && !pe_fits(type, value)) {
        size_t k;
        if (!allow_text) return 0;
        flat = pe_dup(value);
        if (!flat) return 0;
        for (k = 0; flat[k]; k++) if (flat[k] == '\n') flat[k] = ' ';
        type = EX_PROP_TEXT; value = flat;
    }
    t = blk_slice(e, b, &n);
    if (!t) { free(flat); return 0; }
    out = what == 1 ? ex_prop_text_remove(t, n, name, &on) : ex_prop_text_set(t, n, name, type, value, &on);
    free(flat);
    if (!out) { free(t); return 0; }
    pe_apply(e, s, t, n, out, on);
    free(out); free(t);
    if (what == 0 && e->psug_fn && value && value[0]) e->psug_fn(e->psug_user, 3, name, value, NULL, (size_t)type + 1, NULL, 0);   /* offered from now on (ISSUES 114 a) */
    return 1;
}

/* The text a property's box starts with: a list's items with commas between them. */
static char *pe_text_of(const PInfo *p) {
    size_t n = strlen(p->value), i, w = 0;
    char *o = malloc(n * 2 + 1);
    if (!o) return NULL;
    for (i = 0; i < n; i++) {
        if (p->value[i] == '\n' && (p->type == EX_PROP_LIST || p->type == EX_PROP_LINKS)) { o[w++] = ','; o[w++] = ' '; }
        else o[w++] = p->value[i];
    }
    o[w] = 0;
    return o;
}

static void pe_layout(ExEditor *e, ExRenderer *r, size_t bi, float *x, float *y, float *w, float *h);
static int pe_commit(ExEditor *e, size_t bi, int *added);
static int pe_key(ExEditor *e, ExRenderer *r, ExKey key, int mods);

/* ---- a list's items as chips while its box is open (W6c) ---- */
/* Adds an item (blanks at the ends cut off; nothing for an empty one or one that is already there). */
static void pe_item_add(ExEditor *e, const char *t, size_t n) {
    size_t i;
    char *c;
    while (n && (t[0] == ' ' || t[0] == '\t' || t[0] == '\r')) { t++; n--; }
    while (n && (t[n - 1] == ' ' || t[n - 1] == '\t' || t[n - 1] == '\r')) n--;
    if (!n) return;
    for (i = 0; i < e->pe.nitems; i++) if (strlen(e->pe.items[i]) == n && !memcmp(e->pe.items[i], t, n)) return;
    if (e->pe.nitems == e->pe.capitems) {
        size_t nc = e->pe.capitems ? e->pe.capitems * 2 : 8;
        char **ni = realloc(e->pe.items, nc * sizeof *ni);
        if (!ni) return;
        e->pe.items = ni; e->pe.capitems = nc;
    }
    c = malloc(n + 1);
    if (!c) return;
    memcpy(c, t, n); c[n] = 0;
    e->pe.items[e->pe.nitems++] = c;
}

/* Replaces the text of the field. */
static void pe_field_set(ExEditor *e, const char *t, size_t n) {
    size_t old = ex_buffer_size(ex_doc_buffer(e->pe.fd));
    ExChange c;
    ExSel sel;
    c.offset = 0; c.remove_len = old; c.text = t; c.text_len = n;
    sel.anchor = sel.head = n;
    ex_doc_apply(e->pe.fd, &c, 1, 0, &sel, 1);
}

/* What was typed or pasted into the field up to its last comma or line break becomes chips; the rest stays in the field. */
static void pe_split_field(ExEditor *e) {
    size_t n = 0, i, start = 0, last = (size_t)-1;
    char *t;
    if (!e->pe.chips) return;
    t = ex_buffer_text(ex_doc_buffer(e->pe.fd), &n);
    if (!t) return;
    for (i = 0; i < n; i++) if (t[i] == ',' || t[i] == '\n') last = i;
    if (last == (size_t)-1) { free(t); return; }
    for (i = 0; i <= last; i++) if (t[i] == ',' || t[i] == '\n') { pe_item_add(e, t + start, i - start); start = i + 1; }
    for (i = last + 1; i < n && t[i] == ' '; i++) {}
    pe_field_set(e, t + i, n - i);
    free(t);
}

/* The items and what is in the field, one to a line. */
static char *pe_chip_value(ExEditor *e) {
    size_t i, w = 0, cap = 1;
    char *o, *f = NULL;
    size_t fn = 0;
    f = ex_buffer_text(ex_doc_buffer(e->pe.fd), &fn);
    for (i = 0; i < e->pe.nitems; i++) cap += strlen(e->pe.items[i]) + 1;
    cap += fn + 2;
    o = malloc(cap);
    if (!o) { free(f); return NULL; }
    for (i = 0; i < e->pe.nitems; i++) { size_t l = strlen(e->pe.items[i]); if (w) o[w++] = '\n'; memcpy(o + w, e->pe.items[i], l); w += l; }
    if (f) {
        size_t a = 0, z = fn;
        while (a < z && (f[a] == ' ' || f[a] == '\t')) a++;
        while (z > a && (f[z - 1] == ' ' || f[z - 1] == '\t' || f[z - 1] == '\n' || f[z - 1] == '\r')) z--;
        if (z > a) {
            size_t k;
            int dup = 0;
            for (k = 0; k < e->pe.nitems; k++) if (strlen(e->pe.items[k]) == z - a && !memcmp(e->pe.items[k], f + a, z - a)) dup = 1;
            if (!dup) { if (w) o[w++] = '\n'; memcpy(o + w, f + a, z - a); w += z - a; }
        }
    }
    o[w] = 0;
    free(f);
    return o;
}

/* ---- the calendar of a date property's box (W6d) ---- */
/* "YYYY-MM-DD" at the start of the field's text (a time after it is not read), or 0. */
static int pe_parse_date(const char *t, size_t n, int *y, int *m, int *d) {
    int i;
    if (n < 10) return 0;
    for (i = 0; i < 10; i++) if (i == 4 || i == 7 ? t[i] != '-' : (t[i] < '0' || t[i] > '9')) return 0;
    if (n > 10 && t[10] != 'T' && t[10] != ' ') return 0;                        /* a date, or a date and a time: "2027-03-05x" is neither */
    *y = (t[0] - '0') * 1000 + (t[1] - '0') * 100 + (t[2] - '0') * 10 + (t[3] - '0');
    *m = (t[5] - '0') * 10 + (t[6] - '0');
    *d = (t[8] - '0') * 10 + (t[9] - '0');
    return *y > 0 && *m >= 1 && *m <= 12 && *d >= 1 && *d <= ex_days_in_month(*y, *m);
}

/* The calendar shows the date that is in the field (and its month), or none. */
static void pe_cal_sync(ExEditor *e) {
    size_t n = 0;
    char *t;
    int y, m, d;
    if (!e->pe.cal) return;
    t = ex_buffer_text(ex_doc_buffer(e->pe.fd), &n);
    if (t && pe_parse_date(t, n, &y, &m, &d)) ex_calendar_set_selected(e->pe.cal, y, m, d);
    else ex_calendar_set_selected(e->pe.cal, 0, 0, 0);
    free(t);
}

/* The field takes a date: for a date and time the time that was there stays (00:00 if none; the time now when `now`). */
static void pe_cal_set_text(ExEditor *e, int y, int m, int d, int now) {
    char out[96], *old;
    size_t on = 0;
    int hh, mi, k;
    old = ex_buffer_text(ex_doc_buffer(e->pe.fd), &on);
    k = snprintf(out, sizeof out, "%04d-%02d-%02d", y, m, d);
    if (e->pe.cal_kind == 2) {
        if (now) { ex_calendar_today(NULL, NULL, NULL, &hh, &mi); snprintf(out + k, sizeof out - (size_t)k, "T%02d:%02d", hh, mi); }
        else if (old && on >= 16 && (old[10] == 'T' || old[10] == ' ') && on - 10 < sizeof out - (size_t)k - 1) { memcpy(out + k, old + 10, on - 10); out[k + (int)(on - 10)] = 0; }
        else snprintf(out + k, sizeof out - (size_t)k, "T00:00");
    }
    free(old);
    pe_field_set(e, out, strlen(out));
    pe_cal_sync(e);
}

/* What follows a change of the field: chips from commas, the calendar's day. */
static void pe_changed(ExEditor *e) { pe_split_field(e); pe_cal_sync(e); }

/* ---- suggestions under a property's box (W6e): the names the vault uses for a new property, the values it gives to this one ---- */
static int pe_ieq(const char *a, const char *b) {
    for (; *a && *b; a++, b++) { char x = *a, y = *b; if (x >= 'A' && x <= 'Z') x = (char)(x + 32); if (y >= 'A' && y <= 'Z') y = (char)(y + 32); if (x != y) return 0; }
    return *a == *b;
}

/* The type the vault gives a name (an ExPropType), or -1. */
static int pe_psug_type(ExEditor *e, const char *name) {
    ExPropHit h;
    if (!e->psug_fn || e->psug_fn(e->psug_user, 2, name, "", NULL, 0, &h, 1) < 1) return -1;
    return h.type;
}

/* What is offered now: from memory, each frame the box is drawn (the vault's snapshot may arrive while it is open). A new property's name box offers the names the vault uses that
 * the note does not have; a value box of a text or a list offers the values the vault gives that name (not the chips it has). */
static void pe_sug_refresh(ExEditor *e, size_t bi) {
    const char *skip[64];
    size_t nskip = 0, i = 0, fn = 0, n;
    char *f;
    int kind = 0, cnt, k, type = -1;
    e->pe.nhits = 0;
    if (!e->psug_fn || e->psug_off || !e->pe.on || e->pe.cal) return;
    cnt = pinfo_get(e, bi);
    if (cnt < 0) return;
    if (e->pe.adding) { for (k = 0; k < cnt && nskip < 64; k++) skip[nskip++] = e->pi[k].name; }
    else {
        for (k = 0; k < cnt; k++) if (!strcmp(e->pi[k].name, e->pe.name)) type = e->pi[k].type;
        if (type != EX_PROP_TEXT && type != EX_PROP_LIST && type != EX_PROP_LINKS) return;          /* dates, checkboxes and numbers have nothing to pick from */
        kind = 1;
        if (e->pe.chips) for (i = 0; i < e->pe.nitems && nskip < 64; i++) skip[nskip++] = e->pe.items[i];
    }
    f = ex_buffer_text(ex_doc_buffer(e->pe.fd), &fn);
    if (!f) return;
    while (fn && (f[fn - 1] == ' ' || f[fn - 1] == '\n' || f[fn - 1] == '\t')) f[--fn] = 0;
    for (i = 0; i < fn && (f[i] == ' ' || f[i] == '\t'); i++) {}
    n = e->psug_fn(e->psug_user, kind, e->pe.name, f + i, skip, nskip, e->pe.hits, 8);
    if (n == 1 && pe_ieq(e->pe.hits[0].label, f + i)) n = 0;                                      /* what is typed is all there is to offer */
    free(f);
    e->pe.nhits = n;
    e->pe.hkind = kind;
    if (e->pe.hsel >= (int)n) e->pe.hsel = -1;
}

/* Takes suggestion i: a name or a value fills the field, a list's value is a chip. */
static void pe_sug_pick(ExEditor *e, size_t i) {
    char label[160];
    if (i >= e->pe.nhits) return;
    snprintf(label, sizeof label, "%s", e->pe.hits[i].label);
    if (e->pe.chips && !e->pe.adding) { pe_item_add(e, label, strlen(label)); pe_field_set(e, "", 0); }
    else pe_field_set(e, label, strlen(label));
    e->pe.hsel = -1; e->pe.nhits = 0;
}

/* Opens the box of the value of row `row` (0 .. n-1; n is the Add row, whose box takes a name). A checkbox is toggled instead. Returns 1 if something was done. */
static void pe_layout(ExEditor *e, ExRenderer *r, size_t bi, float *x, float *y, float *w, float *h);
/* The box opened at the edge of the view is scrolled into it (ISSUES 107 e): its bottom, or its top if it is taller than the view. */
static void pe_reveal(ExEditor *e, ExRenderer *r, size_t bi) {
    float x, y, w, h, d = 0.0f;
    if (!r || e->vh <= 0.0f) return;
    pe_layout(e, r, bi, &x, &y, &w, &h);
    if (h <= 0.0f) return;
    if (y + h > e->vy + e->vh) d = y + h - (e->vy + e->vh);
    if (y - d < e->vy) d = y - e->vy;                                       /* never past its top */
    if (d != 0.0f) { ex_editor_scroll(e, d); pe_layout(e, r, bi, &x, &y, &w, &h); }
}

static int pe_open(ExEditor *e, ExRenderer *r, size_t bi, size_t row, int select_all) {
    int n = pinfo_get(e, bi), chips;
    char *text = NULL, *value = NULL;
    size_t tn;
    if (n < 0 || row > (size_t)n) return 0;
    if (row < (size_t)n && e->force_name[0] && !strcmp(e->pi[row].name, e->force_name) && !e->pi[row].fixed && !e->pi[row].value[0]) e->pi[row].type = e->force_type;   /* a property just added under a name the vault knows */
    e->force_name[0] = 0;
    if (row < (size_t)n && e->pi[row].type == EX_PROP_CHECKBOX) {
        int on = !strcmp(e->pi[row].value, "true");
        char name[200];
        snprintf(name, sizeof name, "%s", e->pi[row].name);
        pe_close(e);
        pe_write(e, bi, 0, name, EX_PROP_CHECKBOX, on ? "false" : "true", 0);
        return 1;
    }
    chips = row < (size_t)n && (e->pi[row].type == EX_PROP_LIST || e->pi[row].type == EX_PROP_LINKS);
    text = row < (size_t)n && !chips ? pe_text_of(&e->pi[row]) : pe_dup("");
    if (!text) return 0;
    value = chips ? pe_dup(e->pi[row].value) : NULL;
    pe_close(e);
    tn = strlen(text);
    e->pe.fd = ex_doc_create(text, tn);
    e->pe.fe = e->pe.fd ? ex_editor_create(e->pe.fd) : NULL;
    free(text);
    if (!e->pe.fe) { free(value); pe_close(e); return 0; }
    ex_editor_set_mode(e->pe.fe, EX_EDITOR_PLAIN);
    e->pe.fe->tight = 1;
    ex_editor_set_wrap(e->pe.fe, 1);
    ex_editor_set_font(e->pe.fe, e->font, e->size, e->line_pct);
    ex_editor_set_clipboard(e->pe.fe, &e->clip);
    e->pe.on = 1; e->pe.hsel = -1; e->pe.row = row; e->pe.adding = row == (size_t)n; e->pe.ver = ex_doc_version(e->doc);
    if (row < (size_t)n) snprintf(e->pe.name, sizeof e->pe.name, "%s", e->pi[row].name);
    if (select_all && tn) { ExSel s; s.anchor = 0; s.head = tn; ex_doc_set_selections(e->pe.fd, &s, 1); }
    else ex_doc_set_caret(e->pe.fd, tn);
    if (row < (size_t)n && (e->pi[row].type == EX_PROP_DATE || e->pi[row].type == EX_PROP_DATETIME)) {     /* a date: a calendar under the box */
        e->pe.cal = ex_calendar_create();
        ex_calendar_set_week_start(e->pe.cal, e->week_start);
        e->pe.cal_kind = e->pi[row].type == EX_PROP_DATE ? 1 : 2;
        pe_cal_sync(e);
    }
    if (chips) {                                                             /* a list: its items are chips and the field takes the next one */
        size_t a = 0, i;
        e->pe.chips = 1;
        for (i = 0; value && value[i]; i++) if (value[i] == '\n') { pe_item_add(e, value + a, i - a); a = i + 1; }
        if (value) pe_item_add(e, value + a, strlen(value + a));
    }
    free(value);
    pe_reveal(e, r, bi);
    return 1;
}

/* The box's text, tidied for a value: line breaks and runs of blanks are one blank (a comma for a list), the ends are trimmed. */
static char *pe_value(ExEditor *e, int list) {
    size_t n = 0, i, w = 0;
    char *t = ex_buffer_text(ex_doc_buffer(e->pe.fd), &n), *o;
    int blank = 0;
    if (!t) return NULL;
    o = malloc(n + 1);
    if (!o) { free(t); return NULL; }
    for (i = 0; i < n; i++) {
        char c = t[i];
        if (c == '\r') continue;
        if (list && (c == ',' || c == '\n')) { while (w && o[w - 1] == ' ') w--; if (w && o[w - 1] != '\n') o[w++] = '\n'; blank = 1; continue; }
        if (c == '\n' || c == '\t' || c == ' ') { if (!blank && w) { o[w++] = ' '; blank = 1; } continue; }
        o[w++] = c; blank = 0;
    }
    while (w && (o[w - 1] == ' ' || o[w - 1] == '\n')) w--;
    o[w] = 0;
    free(t);
    return o;
}

/* Commits the box. Returns 1 if the box is finished (written, or nothing to write), 0 if the text is refused (the box stays, with its border in the error colour).
 * *added is set when a name was added: its value box is to open. */
static int pe_commit(ExEditor *e, size_t bi, int *added) {
    int n = pinfo_get(e, bi), ok = 0;
    size_t row = e->pe.row;
    char *v;
    if (added) *added = 0;
    if (n < 0) return 1;
    if (!e->pe.adding) {                                                    /* by name: the rows may have moved if the note was changed since the box opened */
        for (row = 0; row < (size_t)n; row++) if (!strcmp(e->pi[row].name, e->pe.name)) break;
        if (row == (size_t)n) return 1;                                     /* the property is gone */
    }
    if (e->pe.adding) {
        size_t k;
        char *name = pe_value(e, 0);
        if (!name) return 0;
        for (k = 0; k < (size_t)n; k++) if (!strcmp(e->pi[k].name, name)) ok = -1;
        if (!*name || ok < 0 || strchr(name, ':') || strchr(name, '#') || strchr(name, '"') || strchr(name, '\'') || name[0] == '-' || name[0] == '[' || name[0] == '{') { free(name); e->pe.bad = 1; return 0; }
        snprintf(e->pe.name, sizeof e->pe.name, "%s", name);
        {   /* a name the vault already uses has its type: a checkbox starts as false, a list as an empty list; a date, a number... start empty and their box is the type's */
            int vt = pe_psug_type(e, name);
            int wtype = vt == EX_PROP_CHECKBOX ? EX_PROP_CHECKBOX : vt == EX_PROP_LIST ? EX_PROP_LIST : EX_PROP_TEXT;
            ok = pe_write(e, bi, 0, name, wtype, vt == EX_PROP_CHECKBOX ? "false" : "", 0);
            if (ok && vt >= 0 && vt != EX_PROP_TEXT && vt != EX_PROP_CHECKBOX) { snprintf(e->force_name, sizeof e->force_name, "%s", name); e->force_type = vt; }
            if (ok && added) *added = vt == EX_PROP_CHECKBOX ? 2 : 1;                   /* 2: there is no value box to open */
        }
        free(name);
        if (!ok) { e->pe.bad = 1; return 0; }
        return 1;
    }
    v = e->pe.chips ? pe_chip_value(e) : pe_value(e, e->pi[row].type == EX_PROP_LIST || e->pi[row].type == EX_PROP_LINKS);
    if (!v) return 0;
    if (!strcmp(v, e->pi[row].value)) { free(v); return 1; }
    {
        char name[200];
        int type = e->pi[row].type, allow = !e->pi[row].fixed;
        snprintf(name, sizeof name, "%s", e->pi[row].name);
        ok = pe_write(e, bi, 0, name, type, v, allow);
    }
    free(v);
    if (!ok) { e->pe.bad = 1; return 0; }
    return 1;
}

/* After a commit: the box of the next (dir 1) or previous (dir -1) property, or none. Checkboxes are passed over. */
static void pe_step(ExEditor *e, ExRenderer *r, int dir) {
    long row = (long)e->pe.row + dir;
    int bi, n;
    ex_doc_seal(e->doc);
    pe_close(e);
    fold_sync(e);
    bi = pe_block(e);
    n = bi >= 0 ? pinfo_get(e, (size_t)bi) : -1;
    if (n < 0) return;
    while (row >= 0 && row < n && e->pi[row].type == EX_PROP_CHECKBOX) row += dir;
    if (row < 0 || row > n) return;
    pe_open(e, r, (size_t)bi, (size_t)row, 1);
}

/* Is the box still where it was opened? A change of the note by anything else (an outside edit, an undo, a pane that closed) closes it. */
static int pe_alive(ExEditor *e) {
    int bi;
    if (!e->pe.on) return 0;
    if (ex_doc_version(e->doc) != e->pe.ver) {                              /* the note changed under the box: what was typed is still written (by the property's name), then the box goes */
        fold_sync(e);
        bi = pe_block(e);
        if (bi >= 0 && !e->pe.adding) { int added; pe_commit(e, (size_t)bi, &added); }
        pe_close(e);
        return 0;
    }
    fold_sync(e);
    bi = pe_block(e);
    if (bi < 0 || pinfo_get(e, (size_t)bi) < 0) { pe_close(e); return 0; }
    return 1;
}

/* Where the box goes: over its cell (the value; the name for a new property), at least 12 em wide and kept inside the view, as many rows high as its text wraps to. */
static void pe_layout(ExEditor *e, ExRenderer *r, size_t bi, float *x, float *y, float *w, float *h) {
    float wx = 0, wy = 0, cw = 0, ch = 0, em = e->size * ex_renderer_scale(r), vpad = (float)ex_px(r, 3), dy = 0, fx, fy;
    int lh = line_height_px(e, r);
    size_t rows, frows, crow = 0, i;
    if (!pe_cell(e, r, bi, e->pe.row, e->pe.adding ? 0 : 1, &wx, &wy, &cw, &ch)) { *x = *y = *w = *h = 0; return; }
    if (cw < 12.0f * em) cw = 12.0f * em;
    if (wx + cw > e->vx + e->vw) wx = e->vx + e->vw - cw;
    if (wx < e->vx) { wx = e->vx; if (cw > e->vw) cw = e->vw; }
    fx = wx; fy = wy + vpad;
    if (e->pe.chips) {                                                      /* the chips flow from the left and wrap; the field follows the last one (W6c) */
        float inset = 0.4f * em, padx = 0.5f * em, gap = 0.35f * em, xw = 0.9f * em, left = wx + inset, right = wx + cw - inset, cx = left, minw = 7.0f * em, chip_h = (float)lh - 2.0f * vpad;
        if (e->pe.nitems > e->pe.cappos) {
            size_t nc = e->pe.nitems + 8;
            void *np = realloc(e->pe.pos, nc * sizeof *e->pe.pos);
            if (np) { e->pe.pos = np; e->pe.cappos = nc; }
        }
        for (i = 0; i < e->pe.nitems && i < e->pe.cappos; i++) {
            const char *it = e->pe.items[i];
            float cwid = ex_text_measure(r, e->font, e->size, it, strlen(it)) + 2.0f * padx + xw;
            if (cwid > right - left) cwid = right - left;
            if (cx > left && cx + cwid > right) { crow++; cx = left; }
            e->pe.pos[i].x = cx; e->pe.pos[i].y = fy + (float)crow * (float)lh + ((float)lh - chip_h) / 2.0f; e->pe.pos[i].w = cwid; e->pe.pos[i].h = chip_h;
            cx += cwid + gap;
        }
        if (right - cx < minw && cx > left) { crow++; cx = left; }
        fx = cx - (float)ex_px(r, 7); fy = fy + (float)crow * (float)lh;
        ex_editor_set_viewport(e->pe.fe, fx, fy, right - fx, 100000.0f);
    } else ex_editor_set_viewport(e->pe.fe, wx, fy, cw, 100000.0f);
    geometry(e->pe.fe, r);
    frows = vrow_total(e->pe.fe);
    if (frows < 1) frows = 1;
    rows = crow + frows;
    *x = wx; *y = wy; *w = cw; *h = (float)rows * (float)lh + 2.0f * vpad;
    if (*h < ch) *h = ch;                                                   /* it covers the whole cell, and the text stands in the middle of it */
    dy = (*h - ((float)rows * (float)lh + 2.0f * vpad)) / 2.0f;
    if (e->pe.chips) { for (i = 0; i < e->pe.nitems && i < e->pe.cappos; i++) e->pe.pos[i].y += dy; }
    ex_editor_set_viewport(e->pe.fe, fx, fy + dy, e->pe.chips ? wx + cw - 0.4f * em - fx : cw, (float)frows * (float)lh);
}

/* The × at the right end of a value cell and the checkbox of a checkbox property; and the box. */
static void props_draw(ExEditor *e, ExRenderer *r, const ExTheme *t, size_t bi, int blink_on) {
    int n = e->readonly ? -1 : pinfo_get(e, bi);
    (void)blink_on;                                                         /* the box is drawn last (pe_overlay) */
    size_t k;
    float em = e->size * ex_renderer_scale(r);
    ExFontMetrics m;
    if (n < 0) return;
    for (k = 0; k < (size_t)n; k++) {
        float wx, wy, cw, ch, ty;
        if (!pe_cell(e, r, bi, k, 1, &wx, &wy, &cw, &ch) || wy + ch < e->vy || wy > e->vy + e->vh) continue;
        ty = wy + ch / 2.0f;
        if (ex_text_metrics(r, e->font, e->size, &m) == 0) ty = wy + (ch - (float)m.line_height) / 2.0f;
        ex_set_clip(r, (int)wx, (int)(wy > e->vy ? wy : e->vy), (int)cw + 1, (int)ch);
        if (e->pi[k].type == EX_PROP_CHECKBOX) {
            float bs = 0.95f * em, bx = wx + 0.3f * em, by = wy + (ch - bs) / 2.0f, bw = (float)ex_px(r, 1.5f);
            int on = !strcmp(e->pi[k].value, "true");
            ex_fill_rect(r, wx, wy, cw, ch, ex_theme_color(t, EX_COLOR_BACKGROUND));
            if (on) ex_fill_round_rect(r, bx, by, bs, bs, 0.2f * bs, ex_theme_color(t, EX_COLOR_ACCENT));
            else ex_stroke_round_rect(r, bx, by, bs, bs, 0.2f * bs, bw, ex_theme_color(t, EX_COLOR_TEXT_MUTED));
            ex_text_draw(r, e->font, e->size, bx + bs + 0.5f * em, ty, on ? "true" : "false", on ? 4 : 5, ex_theme_color(t, EX_COLOR_TEXT));
        }
        ex_set_clip(r, (int)e->vx, (int)(wy > e->vy ? wy : e->vy), (int)e->vw, (int)ch);
        ex_text_draw(r, e->font, e->size, wx + cw + 0.45f * em, ty, "\xC3\x97", 2, ex_theme_color(t, EX_COLOR_TEXT_FAINT));      /* the x stands to the right of the table, where no text is */
    }
    ex_set_clip(r, (int)e->vx, (int)e->vy, (int)e->vw, (int)e->vh);
}

/* The edit box and the calendar of a property: drawn last, over everything the editor drew (the lines after the properties would otherwise be drawn over them). */
static void pe_overlay(ExEditor *e, ExRenderer *r, const ExTheme *t, int blink_on) {
    int bi;
    float em = e->size * ex_renderer_scale(r);
    if (!e->pe.on || !pe_alive(e)) return;
    bi = pe_block(e);
    if (bi < 0) return;
    {
        float x, y, w, h, bw = (float)ex_px(r, 1.5f);
        ExColor edge = ex_theme_color(t, e->pe.bad ? EX_COLOR_ERROR : EX_COLOR_ACCENT);
        pe_layout(e, r, (size_t)bi, &x, &y, &w, &h);
        if (w <= 0) return;
        ex_set_clip(r, (int)e->vx, (int)e->vy, (int)e->vw, (int)e->vh);
        ex_fill_rect(r, x, y, w, h, ex_theme_color(t, EX_COLOR_SURFACE));
        if (e->pe.chips) {
            size_t i;
            float chip_h = (float)line_height_px(e, r) - 2.0f * (float)ex_px(r, 3), tyc = 0;
            ExFontMetrics fm;
            ex_set_clip(r, (int)x, (int)y, (int)w, (int)h);
            for (i = 0; i < e->pe.nitems && i < e->pe.cappos; i++) {
                const char *it = e->pe.items[i];
                float cx = e->pe.pos[i].x, cy = e->pe.pos[i].y, cwid = e->pe.pos[i].w;
                tyc = cy + chip_h / 2.0f;
                if (ex_text_metrics(r, e->font, e->size, &fm) == 0) tyc = cy + (chip_h - (float)fm.line_height) / 2.0f;
                ex_fill_round_rect(r, cx, cy, cwid, chip_h, chip_h / 2.0f, ex_theme_color(t, EX_COLOR_SURFACE_HOVER));
                ex_set_clip(r, (int)(cx + 0.3f * em), (int)cy, (int)(cwid - 1.1f * em - 0.3f * em > 1 ? cwid - 1.4f * em : 1), (int)chip_h);
                ex_text_draw(r, e->font, e->size, cx + 0.5f * em, tyc, it, strlen(it), ex_theme_color(t, EX_COLOR_TEXT));
                ex_set_clip(r, (int)x, (int)y, (int)w, (int)h);
                ex_text_draw(r, e->font, e->size, cx + cwid - 0.5f * em - 0.62f * em, tyc, "\xC3\x97", 2, ex_theme_color(t, EX_COLOR_TEXT_MUTED));
            }
        }
        ex_editor_draw(e->pe.fe, r, t, 1, blink_on);
        ex_set_clip(r, (int)e->vx, (int)e->vy, (int)e->vw, (int)e->vh);
        ex_fill_rect(r, x, y, w, bw, edge); ex_fill_rect(r, x, y + h - bw, w, bw, edge);
        ex_fill_rect(r, x, y, bw, h, edge); ex_fill_rect(r, x + w - bw, y, bw, h, edge);
        pe_sug_refresh(e, (size_t)bi);
        if (e->pe.nhits) {                                                  /* the suggestions stand under the box, or over it when there is no room below (W6e) */
            float rowh = (float)line_height_px(e, r), sw = w < 14.0f * em ? 14.0f * em : w, sh = rowh * (float)e->pe.nhits + 2.0f * (float)ex_px(r, 3), sx = x, sy = y + h + 0.3f * em;
            size_t k;
            ExFontMetrics sfm;
            if (sx + sw > e->vx + e->vw) sx = e->vx + e->vw - sw;
            if (sx < e->vx) sx = e->vx;
            if (sy + sh > e->vy + e->vh) sy = y - sh - 0.3f * em;
            if (sy < e->vy) sy = e->vy;
            e->pe.sx = sx; e->pe.sy = sy + (float)ex_px(r, 3); e->pe.sw = sw; e->pe.srow = rowh;
            ex_set_clip(r, (int)e->vx, (int)e->vy, (int)e->vw, (int)e->vh);
            ex_fill_round_rect(r, sx, sy, sw, sh, 0.4f * em, ex_theme_color(t, EX_COLOR_SURFACE));
            ex_stroke_round_rect(r, sx, sy, sw, sh, 0.4f * em, (float)ex_px(r, 1), ex_theme_color(t, EX_COLOR_BORDER));
            for (k = 0; k < e->pe.nhits; k++) {
                float ry = e->pe.sy + rowh * (float)k, ty2 = ry + rowh / 2.0f;
                char detail[48];
                int dn;
                if (ex_text_metrics(r, e->font, e->size, &sfm) == 0) ty2 = ry + (rowh - (float)sfm.line_height) / 2.0f;
                if ((int)k == e->pe.hsel) ex_fill_round_rect(r, sx + (float)ex_px(r, 2), ry, sw - (float)ex_px(r, 4), rowh, 0.3f * em, ex_theme_color(t, EX_COLOR_SELECTION));
                ex_text_draw(r, e->font, e->size, sx + 0.7f * em, ty2, e->pe.hits[k].label, strlen(e->pe.hits[k].label), ex_theme_color(t, EX_COLOR_TEXT));
                if (e->pe.hkind == 0) dn = snprintf(detail, sizeof detail, "%s", ex_prop_type_name(e->pe.hits[k].type));
                else dn = e->pe.hits[k].count > 0 ? snprintf(detail, sizeof detail, "%ld", e->pe.hits[k].count) : 0;
                if (dn > 0) ex_text_draw(r, e->font, e->size * 0.85f, sx + sw - 0.7f * em - ex_text_measure(r, e->font, e->size * 0.85f, detail, (size_t)dn), ty2, detail, (size_t)dn, ex_theme_color(t, EX_COLOR_TEXT_MUTED));
            }
        }
        if (e->pe.cal) {                                                    /* the calendar stands under the box, or over it when there is no room below (W6d) */
            float cw, ch, cx = x, cy, gap = 0.3f * em;
            ex_calendar_size(e->pe.cal, r, e->size, &cw, &ch);
            if (cx + cw > e->vx + e->vw) cx = e->vx + e->vw - cw;
            if (cx < e->vx) cx = e->vx;
            cy = y + h + gap;
            if (cy + ch > e->vy + e->vh) cy = y - ch - gap;
            if (cy < e->vy) cy = e->vy + e->vh - ch > e->vy ? e->vy + e->vh - ch : e->vy;
            ex_set_clip(r, (int)e->vx, (int)e->vy, (int)e->vw, (int)e->vh);
            ex_calendar_draw(e->pe.cal, r, t, e->font, e->size, cx, cy);
        }
    }
}

/* Mouse: with the box open a press inside it (and the drag that follows) is the box's; a press outside commits it (or closes it if the text is refused) and is then an
 * ordinary press. Without it a press in a value cell or the Add row starts an edit. Returns 1 if the press was taken. */
static int pe_mouse(ExEditor *e, ExRenderer *r, ExMouse kind, float x, float y, int mods, int clicks) {
    int bi;
    size_t k, nc;
    BView *bv;
    if (e->readonly || e->mode != EX_EDITOR_LIVE || !e->blocks_on) return 0;
    if (e->pe.on) {
        float bx, by, bw, bh;
        if (!pe_alive(e)) return 0;
        bi = pe_block(e);
        pe_layout(e, r, (size_t)bi, &bx, &by, &bw, &bh);
        if (e->pe.drag && kind != EX_MOUSE_DOWN) { ex_editor_mouse(e->pe.fe, r, kind, x, y, mods, clicks); if (kind == EX_MOUSE_UP) e->pe.drag = 0; return 1; }
        if (e->pe.cal_press && kind != EX_MOUSE_DOWN) { if (kind == EX_MOUSE_UP) e->pe.cal_press = 0; return 1; }
        if (e->pe.nhits && kind == EX_MOUSE_DOWN && x >= e->pe.sx && x < e->pe.sx + e->pe.sw && y >= e->pe.sy && e->pe.srow > 0 && y < e->pe.sy + e->pe.srow * (float)e->pe.nhits) {   /* a suggestion (W6e) */
            int chip = e->pe.chips && !e->pe.adding;
            pe_sug_pick(e, (size_t)((y - e->pe.sy) / e->pe.srow));
            e->pe.bad = 0;
            if (!chip) pe_key(e, r, EX_KEY_ENTER, 0);                      /* a name or a text is complete: as if Enter was pressed */
            return 1;
        }
        if (e->pe.cal && kind == EX_MOUSE_DOWN && ex_calendar_contains(e->pe.cal, x, y)) {              /* a press in the calendar (W6d) */
            int cy, cm, cd;
            ExCalEvent ev = ex_calendar_press(e->pe.cal, x, y, &cy, &cm, &cd);
            int done = 0, added;
            e->pe.cal_press = 1; e->pe.bad = 0;
            if (ev == EX_CAL_PICK || ev == EX_CAL_TODAY) { pe_cal_set_text(e, cy, cm, cd, ev == EX_CAL_TODAY); done = e->pe.cal_kind == 1; }    /* a date is done; a date and time waits for the time */
            else if (ev == EX_CAL_CLEAR) { pe_field_set(e, "", 0); pe_cal_sync(e); done = 1; }
            if (done) {
                if (pe_commit(e, (size_t)bi, &added)) { ex_doc_seal(e->doc); pe_close(e); }
            }
            return 1;
        }
        if (kind != EX_MOUSE_DOWN) return 0;
        if (e->pe.chips && bw > 0 && x >= bx && x < bx + bw && y >= by && y < by + bh) {                 /* the x of a chip takes that item out (W6c) */
            size_t i;
            float em = e->size * ex_renderer_scale(r);
            for (i = 0; i < e->pe.nitems && i < e->pe.cappos; i++)
                if (x >= e->pe.pos[i].x + e->pe.pos[i].w - 1.4f * em && x < e->pe.pos[i].x + e->pe.pos[i].w && y >= e->pe.pos[i].y && y < e->pe.pos[i].y + e->pe.pos[i].h) {
                    free(e->pe.items[i]);
                    memmove(e->pe.items + i, e->pe.items + i + 1, (e->pe.nitems - i - 1) * sizeof *e->pe.items);
                    e->pe.nitems--;
                    return 1;
                }
        }
        if (bw > 0 && x >= bx && x < bx + bw && y >= by && y < by + bh) { e->pe.drag = 1; ex_editor_mouse(e->pe.fe, r, kind, x, y, mods, clicks); return 1; }
        {
            unsigned long ver0 = ex_doc_version(e->doc);
            int added = 0;
            size_t row = e->pe.row;
            if (!pe_commit(e, (size_t)bi, &added)) pe_close(e);
            else if (added) { ex_doc_seal(e->doc); pe_close(e); fold_sync(e); bi = pe_block(e); if (bi >= 0 && added == 1) pe_open(e, r, (size_t)bi, row, 0); return 1; }
            else { ex_doc_seal(e->doc); pe_close(e); }
            if (ex_doc_version(e->doc) != ver0) return 0;                     /* the picture is about to change: this click is an ordinary one */
        }
        if (kind != EX_MOUSE_DOWN) return 0;
    }
    if (kind != EX_MOUSE_DOWN || (mods & (EX_MOD_PRIMARY | EX_MOD_ALT | EX_MOD_SHIFT))) return 0;
    if (!e->nblk || y < e->vy || y >= e->vy + e->vh || x < e->vx || x >= e->vx + e->vw) return 0;
    fold_sync(e);
    bi = pe_block(e);
    if (bi < 0 || pinfo_get(e, (size_t)bi) < 0) return 0;
    bv = bview_find(e, (size_t)bi);
    if (!bv || !bv->v) return 0;
    for (k = 0; k < e->pi_n; k++) {                                                            /* the x right of a value: removes the property */
        float wx, wy, cw, ch;
        if (pe_cell(e, r, (size_t)bi, k, 1, &wx, &wy, &cw, &ch) && x >= wx + cw && x < wx + cw + 1.8f * e->size * ex_renderer_scale(r) && y >= wy && y < wy + ch) {
            char name[200];
            snprintf(name, sizeof name, "%s", e->pi[k].name);
            pe_write(e, (size_t)bi, 1, name, 0, NULL, 0);
            return 1;
        }
    }
    nc = ex_readingview_cell_count(bv->v);
    for (k = 0; k < nc; k++) {
        int rw, cl;
        float cx, cy, cw, ch, wx, wy;
        if (!ex_readingview_cell(bv->v, k, &rw, &cl, &cx, &cy, &cw, &ch)) continue;
        if (!pe_cell(e, r, (size_t)bi, (size_t)rw, (size_t)cl, &wx, &wy, &cw, &ch)) continue;
        if (x < wx || x >= wx + cw || y < wy || y >= wy + ch) continue;
        if ((size_t)rw == e->pi_n) { return pe_open(e, r, (size_t)bi, (size_t)rw, 0); }       /* the Add row */
        if (cl == 0) return 0;                                                                 /* a key: the caret goes to the source as it did */
        return pe_open(e, r, (size_t)bi, (size_t)rw, 0);
    }
    return 0;
}

/* Keys while the box is open: Enter commits, Escape throws it away, Tab and Shift+Tab commit and go to the next or previous property; the rest is the box's own. */
static int pe_key(ExEditor *e, ExRenderer *r, ExKey key, int mods) {
    int bi, added = 0;
    if (!pe_alive(e)) return 0;
    bi = pe_block(e);
    if (key == EX_KEY_ESCAPE) { pe_close(e); return 1; }
    if (e->pe.nhits && !(mods & (EX_MOD_PRIMARY | EX_MOD_ALT | EX_MOD_SHIFT))) {                    /* the suggestions (W6e): Up and Down choose, Enter and Tab take the chosen one */
        if (key == EX_KEY_DOWN) { e->pe.hsel++; if (e->pe.hsel >= (int)e->pe.nhits) e->pe.hsel = -1; return 1; }
        if (key == EX_KEY_UP) { e->pe.hsel--; if (e->pe.hsel < -1) e->pe.hsel = (int)e->pe.nhits - 1; return 1; }
        if ((key == EX_KEY_ENTER || key == EX_KEY_TAB) && e->pe.hsel >= 0) {
            int chip = e->pe.chips && !e->pe.adding;
            pe_sug_pick(e, (size_t)e->pe.hsel);
            if (chip && key == EX_KEY_ENTER) return 1;                    /* a chip: the box stays; Enter on the empty field then commits */
        }
    }
    if (e->pe.cal && !(mods & (EX_MOD_PRIMARY | EX_MOD_ALT | EX_MOD_SHIFT)) && (key == EX_KEY_UP || key == EX_KEY_DOWN || key == EX_KEY_PAGE_UP || key == EX_KEY_PAGE_DOWN)) {
        int y, m, d;                                                        /* Up and Down: a week back and on; Page Up and Page Down: a month (W6d) */
        ex_calendar_move(e->pe.cal, key == EX_KEY_UP ? -7 : key == EX_KEY_DOWN ? 7 : 0, key == EX_KEY_PAGE_UP ? -1 : key == EX_KEY_PAGE_DOWN ? 1 : 0);
        if (ex_calendar_selected(e->pe.cal, &y, &m, &d)) pe_cal_set_text(e, y, m, d, 0);
        e->pe.bad = 0;
        return 1;
    }
    if (e->pe.chips && key == EX_KEY_ENTER) {                               /* Enter with something in the field makes it a chip; with nothing in it, Enter commits (W6c) */
        size_t fn = 0, i;
        char *f = ex_buffer_text(ex_doc_buffer(e->pe.fd), &fn);
        int word = 0;
        for (i = 0; f && i < fn; i++) if (f[i] != ' ' && f[i] != '\t' && f[i] != '\n' && f[i] != '\r') word = 1;
        if (word) { pe_item_add(e, f, fn); pe_field_set(e, "", 0); free(f); e->pe.bad = 0; return 1; }
        free(f);
    }
    if (e->pe.chips && key == EX_KEY_BACKSPACE && !(mods & (EX_MOD_PRIMARY | EX_MOD_ALT | EX_MOD_SHIFT)) && e->pe.nitems && ex_buffer_size(ex_doc_buffer(e->pe.fd)) == 0) {
        free(e->pe.items[--e->pe.nitems]);                                  /* Backspace in an empty field takes the last chip out */
        return 1;
    }
    if (key == EX_KEY_ENTER || key == EX_KEY_TAB) {
        size_t row = e->pe.row;
        int tab = key == EX_KEY_TAB, back = tab && (mods & EX_MOD_SHIFT);
        if (!pe_commit(e, (size_t)bi, &added)) return 1;
        if (added) { ex_doc_seal(e->doc); pe_close(e); fold_sync(e); bi = pe_block(e); if (bi >= 0 && added == 1) pe_open(e, r, (size_t)bi, row, 0); return 1; }
        if (tab) { (void)row; pe_step(e, r, back ? -1 : 1); }
        else { ex_doc_seal(e->doc); pe_close(e); }
        return 1;
    }
    e->pe.bad = 0;
    ex_editor_key(e->pe.fe, r, key, mods);
    pe_changed(e);                                                          /* a paste of "a, b, c" is three chips; a typed date moves the calendar */
    return 1;
}

void ex_editor_set_prop_suggest(ExEditor *e, ExPropSuggestFn fn, void *user) { e->psug_fn = fn; e->psug_user = user; }
void ex_editor_set_prop_suggestions(ExEditor *e, int on) { if (e) { e->psug_off = !on; if (!on) e->pe.nhits = 0; } }
size_t ex_editor_prop_hit_count(const ExEditor *e) { return e->pe.on ? e->pe.nhits : 0; }
int ex_editor_prop_hit_selected(const ExEditor *e) { return e->pe.on && e->pe.nhits ? e->pe.hsel : -1; }
int ex_editor_prop_hit(const ExEditor *e, size_t i, char *label, size_t cap, float *x, float *y, float *w, float *h) {
    if (!e->pe.on || i >= e->pe.nhits) return 0;
    if (label && cap) snprintf(label, cap, "%s", e->pe.hits[i].label);
    if (x) *x = e->pe.sx;
    if (y) *y = e->pe.sy + e->pe.srow * (float)i;
    if (w) *w = e->pe.sw;
    if (h) *h = e->pe.srow;
    return 1;
}
int ex_editor_prop_box_open(const ExEditor *e) { return e->pe.on; }
const ExCalendar *ex_editor_prop_calendar(const ExEditor *e) { return e->pe.on ? e->pe.cal : NULL; }
int ex_editor_pointer_moved(ExEditor *e, float x, float y, int inside) {
    int changed;
    if (!e) return 0;
    changed = inside != e->hover_in || (inside && y != e->hover_y);         /* the line under the pointer shows its fold marker (ISSUES 89) */
    e->hover_in = inside; e->hover_y = y;
    (void)x;
    if (e->pe.on && e->pe.cal && ex_calendar_hover(e->pe.cal, x, y, inside)) changed = 1;
    return changed;
}
size_t ex_editor_prop_chip_count(const ExEditor *e) { return e->pe.on ? e->pe.nitems : 0; }
int ex_editor_prop_chip(const ExEditor *e, size_t i, char *text, size_t cap, float *x, float *y, float *w, float *h) {
    if (!e->pe.on || i >= e->pe.nitems || i >= e->pe.cappos) return 0;
    if (text && cap) snprintf(text, cap, "%s", e->pe.items[i]);
    if (x) *x = e->pe.pos[i].x;
    if (y) *y = e->pe.pos[i].y;
    if (w) *w = e->pe.pos[i].w;
    if (h) *h = e->pe.pos[i].h;
    return 1;
}
/* Writes what is in the open box and closes it (the note or the window is going away: typed text is never thrown away without Escape). */
void ex_editor_prop_box_commit(ExEditor *e) {
    int bi, added;
    if (!e->pe.on) return;
    if (pe_alive(e) && (bi = pe_block(e)) >= 0) pe_commit(e, (size_t)bi, &added);
    pe_close(e);
}
size_t ex_editor_prop_box_text(const ExEditor *e, char *out, size_t cap) {
    size_t n = 0;
    char *t;
    if (!e->pe.on || !cap) { if (cap) out[0] = 0; return 0; }
    t = ex_buffer_text(ex_doc_buffer(e->pe.fd), &n);
    if (!t) { out[0] = 0; return 0; }
    if (n >= cap) n = cap - 1;
    memcpy(out, t, n); out[n] = 0; free(t);
    return n;
}
/* The cell of the drawn properties (row; col 0 the key, 1 the value; row n is the Add row) in window pixels as the last draw placed it. */
int ex_editor_prop_cell(ExEditor *e, ExRenderer *r, size_t row, int col, float *x, float *y, float *w, float *h) {
    float a, b, c, d;
    int bi;
    fold_sync(e);
    bi = pe_block(e);
    if (bi < 0 || !pe_cell(e, r, (size_t)bi, row, (size_t)col, &a, &b, &c, &d)) return 0;
    if (x) *x = a;
    if (y) *y = b;
    if (w) *w = c;
    if (h) *h = d;
    return 1;
}
void ex_editor_set_prop_type_hook(ExEditor *e, int (*fn)(void *user, const char *name), void *user) {
    if (e->ptype_fn == fn && e->ptype_user == user) return;                  /* the application sets it with the rest, often: only a change starts the rows over */
    e->ptype_fn = fn; e->ptype_user = user;
    pinfo_free(e);
}

/* Measures what the screen needs, and keeps the place the view is at when the measures change the rows above it. */
static void wrap_sync(ExEditor *e, ExRenderer *r) {
    size_t n, i, pass;
    float avail;
    int px, lh;
    unsigned long ver;
    if (!wrap_active(e)) return;
    n = line_count(e);
    avail = wrap_avail(e, r); px = line_px(e, r); ver = ex_doc_version(e->doc);
    if (e->avgw <= 0.0f || e->wrap_px != px || e->wrap_font != ex_font_id(e->font) || e->wrap_fgen != ex_fontlib_generation(ex_renderer_fonts(r))) {
        static const char sample[] = "The quick brown fox jumps over the lazy dog";
        e->avgw = ex_text_measure(r, e->font, e->size, sample, sizeof sample - 1) / (float)(sizeof sample - 1);
        if (e->avgw <= 0.0f) e->avgw = (float)px * 0.5f;
    }
    if (!e->nseg || e->wn == 0 || e->wrap_doc != e->doc || e->wrap_w != avail || e->wrap_px != px || e->wrap_font != ex_font_id(e->font) || e->wrap_fgen != ex_fontlib_generation(ex_renderer_fonts(r)) || e->wrap_mode != e->mode) {
        wrap_reset(e, n);
    } else if (ver != e->wrap_ver) wrap_remap(e, n, ver);
    if (e->wn != n) wrap_reset(e, n);
    if (!e->nseg) return;
    e->wrap_doc = e->doc; e->wrap_ver = ver; e->wrap_w = avail; e->wrap_px = px; e->wrap_font = ex_font_id(e->font); e->wrap_fgen = ex_fontlib_generation(ex_renderer_fonts(r)); e->wrap_mode = e->mode;
    if (e->mode != EX_EDITOR_PLAIN) ensure_md(e);
    if (e->md_chg) {   /* lines whose tokens changed without being edited (a fence opened above a heading, a heading closed by one): their rows were measured for the old tokens */
        size_t size = ex_buffer_size(buf(e)), a0 = e->md_chg_lo > size ? size : e->md_chg_lo, b0 = e->md_chg_hi > size ? size : e->md_chg_hi, la = ex_buffer_line_of_offset(buf(e), a0), lb = ex_buffer_line_of_offset(buf(e), b0), k;
        for (k = la; k <= lb && k < e->wn; k++) e->nseg[k] = 0;
        e->vpre_ok = 0;
        e->md_chg = 0;
    }
    lh = line_height_px(e, r);
    {
        size_t caret = ex_buffer_line_of_offset(buf(e), ex_doc_sel(e->doc, ex_doc_primary(e->doc)).head);
        unsigned long sig = ver * 31u + sel_sig(e);
        /* The syntax shows where the caret is, so the rows of the caret's line (and of the one it left) are measured again when the text or a selection has changed.
         * They were measured again at every call, which is several for each frame and one for each pass of the main loop, and each time the rows of the whole note
         * were added up again (ISSUES 102). */
        if (e->mode == EX_EDITOR_LIVE && sig != e->wrap_sig) { if (caret < e->wn) e->nseg[caret] = 0; if (e->wrap_caret < e->wn) e->nseg[e->wrap_caret] = 0; }
        e->wrap_caret = caret;
        e->wrap_sig = sig;
    }
    for (pass = 0; pass < 3; pass++) {
        size_t top, bottom, l0, l1, anchor, changed = 0;
        float within;
        if (!e->vpre_ok) wrap_prefix(e);
        top = (size_t)(ts(e) > 0 ? ts(e) / (float)lh : 0);
        bottom = (size_t)((ts(e) + e->vh) / (float)lh) + 1;
        l0 = line_of_vrow(e, top, NULL);
        l1 = line_of_vrow(e, bottom, NULL);
        anchor = l0;
        within = ts(e) - (float)e->vpre[anchor] * (float)lh;
        l0 = l0 > 30 ? l0 - 30 : 0;
        l1 = l1 + 30 < e->wn ? l1 + 30 : e->wn - 1;
        {   /* the caret line is measured too: the view follows the caret */
            size_t caret = e->wrap_caret;
            if (caret < e->wn && e->nseg[caret] == 0) { WrapLine w; wrap_line(e, r, caret, &w); e->nseg[caret] = (uint32_t)line_rows(e, caret, w.n); wl_free(&w); changed++; }
        }
        if (e->nblk) changed += blocks_rows(e, r, l0, l1, lh);
        for (i = l0; i <= l1 && i < e->wn; i++) {
            WrapLine w;
            if (e->nseg[i] || line_hidden(e, i)) continue;
            wrap_line(e, r, i, &w);
            e->nseg[i] = (uint32_t)line_rows(e, i, w.n);
            wl_free(&w);
            changed++;
        }
        if (!changed) break;
        wrap_prefix(e);
        e->scroll_y = (float)e->vpre[anchor] * (float)lh + within + e->head;
        if (e->scroll_y < 0) e->scroll_y = 0;
    }
    e->last_rows = e->vpre_ok ? e->vpre[e->wn] : 0;
}

/* Rows geometry for the places that work in rows: call before using vrow_*. */
static void geometry(ExEditor *e, ExRenderer *r) { fold_sync(e); wrap_sync(e, r); }

/* Where the row of an offset is: the line, which of its segments, and the segments. The caller frees w. */
static size_t seg_of(ExEditor *e, ExRenderer *r, size_t line, size_t off, WrapLine *w) {
    size_t k = 0;
    wrap_line(e, r, line, w);
    while (k + 1 < w->n && off >= w->start[k + 1]) k++;
    return k;
}

/* The offset in a row for an x measured from the left edge of the text; it stays inside the row. */
static size_t offset_in_row(ExEditor *e, ExRenderer *r, size_t line, const WrapLine *w, size_t seg, float x) {
    size_t off = offset_at_x(e, r, line, x + w->x[seg]);
    if (off < w->start[seg]) off = w->start[seg];
    if (seg + 1 < w->n && off >= w->start[seg + 1]) off = prev_boundary(e, w->start[seg + 1]);
    return off;
}

static void sync_goal(ExEditor *e, size_t n) {
    if (e->ngoal != n) {
        float *g = realloc(e->goal, (n ? n : 1) * sizeof *g);
        size_t i;
        if (!g) return;
        e->goal = g;
        for (i = 0; i < n; i++) g[i] = -1.0f;
        e->ngoal = n;
    }
}

static int cell_visible(ExEditor *e, ExRenderer *r);
static int cell_key(ExEditor *e, ExRenderer *r, ExEditAction act, int extend);
static char *cell_text(const char *t, size_t len, size_t *out_len);
static int cell_press(ExEditor *e, ExRenderer *r, float x, float y, int clicks);
static void cell_drag(ExEditor *e, ExRenderer *r, float x);
static int in_active_cell(ExEditor *e, ExRenderer *r, float x, float y);
static int edit_cell_src(ExEditor *e, struct ECell *ec);
static void ensure_visible(ExEditor *e, ExRenderer *r) {
    ExSel p;
    size_t line, seg = 0, pre;
    int lh;
    float top, bottom;
    if (e->vh <= 0 || !e->font) return;
    geometry(e, r);
    if (cell_visible(e, r)) return;                                          /* the caret is in a cell of a drawn table (W5) */
    p = ex_doc_sel(e->doc, ex_doc_primary(e->doc));
    line = ex_buffer_line_of_offset(buf(e), p.head);
    lh = line_height_px(e, r);
    if (wrap_active(e)) { WrapLine w; seg = seg_of(e, r, line, p.head, &w); wl_free(&w); }
    pre = seg_row(e, line, seg);
    top = (float)(vrow_of_line(e, line) + pre) * (float)lh;
    bottom = top + (float)lh;
    if (top < ts(e)) e->scroll_y = (vrow_of_line(e, line) == 0 && seg == 0) ? 0 : top + e->head;     /* the first line: back to the very top, where the header shows */                       /* the first row: back to the very top, where the header shows */
    else if (bottom > ts(e) + e->vh) e->scroll_y = bottom - e->vh + e->head;
    if (e->scroll_y < 0) e->scroll_y = 0;
}

/* Replaces the selections; keep_anchor extends instead of collapsing. */
static void set_heads(ExEditor *e, ExRenderer *r, const size_t *heads, int keep_anchor, int vertical) {
    size_t n = ex_doc_sel_count(e->doc), i;
    ExSel *s = malloc((n ? n : 1) * sizeof *s);
    float *saved = NULL;
    if (!s) return;
    if (vertical && e->ngoal == n) { saved = malloc(n * sizeof *saved); if (saved) memcpy(saved, e->goal, n * sizeof *saved); }
    for (i = 0; i < n; i++) {
        ExSel old = ex_doc_sel(e->doc, i);
        s[i].head = heads[i];
        s[i].anchor = keep_anchor ? old.anchor : heads[i];
    }
    ex_doc_set_selections(e->doc, s, n);
    sync_goal(e, ex_doc_sel_count(e->doc));
    if (saved && e->ngoal == n) memcpy(e->goal, saved, n * sizeof *saved);
    free(saved);
    free(s);
    e->last_vertical = vertical;
    ensure_visible(e, r);
}

static void move_horizontal(ExEditor *e, ExRenderer *r, int dir, int word, int shift) {
    size_t n = ex_doc_sel_count(e->doc), i;
    size_t *heads = malloc((n ? n : 1) * sizeof *heads);
    if (!heads) return;
    for (i = 0; i < n; i++) {
        ExSel s = ex_doc_sel(e->doc, i);
        if (!shift && s.anchor != s.head) heads[i] = dir < 0 ? lo(s) : hi(s); /* collapse to the edge */
        else heads[i] = word ? word_move(e, s.head, dir) : (dir < 0 ? prev_boundary(e, s.head) : next_boundary(e, s.head));
        heads[i] = skip_hidden(e, heads[i], dir);
    }
    set_heads(e, r, heads, shift, 0);
    free(heads);
}

static void move_vertical(ExEditor *e, ExRenderer *r, int lines, int shift) {
    size_t n = ex_doc_sel_count(e->doc), i, rows;
    size_t *heads = malloc((n ? n : 1) * sizeof *heads);
    if (!heads) return;
    geometry(e, r);
    rows = vrow_total(e);
    sync_goal(e, n);
    for (i = 0; i < n; i++) {
        ExSel s = ex_doc_sel(e->doc, i);
        size_t line = ex_buffer_line_of_offset(buf(e), s.head), seg, tseg, target;
        WrapLine w, tw;
        float x;
        long t;
        seg = seg_of(e, r, line, s.head, &w);
        x = (e->last_vertical && e->goal && e->goal[i] >= 0) ? e->goal[i] : x_of(e, r, line, s.head) - w.x[seg];
        t = (long)(vrow_of_line(e, line) + seg_row(e, line, seg)) + lines;                 /* moves by rows on the screen: hidden lines are skipped, wrapped lines count each row */
        wl_free(&w);
        if (e->goal) e->goal[i] = x;
        if (t < 0) { heads[i] = 0; if (e->goal) e->goal[i] = -1; continue; }
        if ((size_t)t >= rows) {
            size_t last = line_of_vrow(e, rows - 1, NULL), st, en, nx;
            if (last + 1 >= line_count(e)) heads[i] = ex_buffer_size(buf(e));
            else { line_range(e, last, &st, &en, &nx); heads[i] = en; }
            if (e->goal) e->goal[i] = -1;
            continue;
        }
        if (lines != 0 && vrow_is_air(e, (size_t)t)) {                           /* the blank row above a heading is passed over, in the direction of the move */
            while (t > 0 && (size_t)t + 1 < rows && vrow_is_air(e, (size_t)t)) t += lines < 0 ? -1 : 1;
        }
        target = line_of_vrow(e, (size_t)t, &tseg);
        if (lines < 0 && e->nblk) {                                                      /* up into a drawn block: its last line (down lands on its first), and the lines then go one by one (W5) */
            int bk = blk_drawn_at(e, target);
            if (bk >= 0 && e->blk[bk].last > e->blk[bk].first && line > e->blk[bk].last) { target = e->blk[bk].last; tseg = 0; }
        }
        wrap_line(e, r, target, &tw);
        if (tseg >= tw.n) tseg = tw.n - 1;
        heads[i] = offset_in_row(e, r, target, &tw, tseg, x);
        wl_free(&tw);
    }
    set_heads(e, r, heads, shift, 1);
    free(heads);
}

static void move_line_edge(ExEditor *e, ExRenderer *r, int to_end, int shift) {
    size_t n = ex_doc_sel_count(e->doc), i;
    size_t *heads = malloc((n ? n : 1) * sizeof *heads);
    if (!heads) return;
    geometry(e, r);
    for (i = 0; i < n; i++) {
        ExSel s = ex_doc_sel(e->doc, i);
        size_t line = ex_buffer_line_of_offset(buf(e), s.head), st, en, nx, seg = 0;
        WrapLine w;
        line_range(e, line, &st, &en, &nx);
        seg = seg_of(e, r, line, s.head, &w);                          /* a wrapped line has an end and a start for each row */
        if (to_end) heads[i] = seg + 1 < w.n ? prev_boundary(e, w.start[seg + 1]) : en;
        else heads[i] = w.start[seg];
        wl_free(&w);
    }
    set_heads(e, r, heads, shift, 0);
    free(heads);
}

static void move_doc_edge(ExEditor *e, ExRenderer *r, int to_end, int shift) {
    size_t heads[1];
    fold_sync(e);
    heads[0] = to_end ? ex_buffer_size(buf(e)) : 0;
    if (to_end) heads[0] = skip_hidden(e, heads[0], -1);                 /* a folded end of the text: the end of its header */
    /* one caret at the edge: keep it simple */
    if (!shift) { ex_doc_set_caret(e->doc, heads[0]); sync_goal(e, 1); ensure_visible(e, r); return; }
    {
        ExSel s = ex_doc_sel(e->doc, ex_doc_primary(e->doc));
        s.head = heads[0];
        ex_doc_set_selections(e->doc, &s, 1);
        sync_goal(e, 1);
        ensure_visible(e, r);
    }
}

/* ---- editing ---- */

typedef struct Range { size_t a, b; } Range;

static int cmp_range(const void *x, const void *y) {
    const Range *p = x, *q = y;
    if (p->a != q->a) return p->a < q->a ? -1 : 1;
    return p->b < q->b ? -1 : p->b > q->b;
}

static void delete_ranges(ExEditor *e, ExRenderer *r, Range *rg, size_t n) {
    size_t i, m = 0;
    ExChange *ch;
    if (n == 0) return;
    qsort(rg, n, sizeof *rg, cmp_range);
    for (i = 0; i < n; i++) { /* union of overlapping ranges */
        if (rg[i].a == rg[i].b) continue;
        if (m > 0 && rg[i].a <= rg[m - 1].b) { if (rg[i].b > rg[m - 1].b) rg[m - 1].b = rg[i].b; }
        else rg[m++] = rg[i];
    }
    if (m == 0) return;
    ch = malloc(m * sizeof *ch);
    if (!ch) return;
    for (i = 0; i < m; i++) { ch[i].offset = rg[i].a; ch[i].remove_len = rg[i].b - rg[i].a; ch[i].text = ""; ch[i].text_len = 0; }
    ex_doc_apply(e->doc, ch, m, 0, NULL, 0);
    free(ch);
    e->last_vertical = 0;
    ensure_visible(e, r);
}

/* Is the caret where Markdown has no meaning (front matter, a fenced code block, a math, comment or HTML block)? The typing helpers stay out. */
static int literal_cb(const ExMdSpan *sp, void *user) {
    if (sp->kind == EX_MD_FRONTMATTER || sp->kind == EX_MD_CODE_BLOCK || sp->kind == EX_MD_CODE_BODY || sp->kind == EX_MD_MATH_BLOCK ||
        sp->kind == EX_MD_COMMENT_BLOCK || sp->kind == EX_MD_HTML_BLOCK) *(int *)user = 1;
    return 0;
}
typedef struct LitEnd { size_t at; int kind; size_t start; int found; } LitEnd;
/* A literal block whose span reaches the newline before the empty last line. */
static int literal_end_cb(const ExMdSpan *sp, void *user) {
    LitEnd *le = user;
    if ((sp->kind == EX_MD_CODE_BLOCK || sp->kind == EX_MD_MATH_BLOCK || sp->kind == EX_MD_COMMENT_BLOCK || sp->kind == EX_MD_FRONTMATTER) && sp->end >= le->at && !le->found) {
        le->found = 1; le->kind = (int)sp->kind; le->start = sp->start;
    }
    return 0;
}

/* Is the block that ends on the line above the empty last line still open (no closing line yet)? */
static int literal_open_above(ExEditor *e, size_t last_nl) {
    char ln[160];
    size_t ls, n, i = 0;
    LitEnd le;
    le.at = last_nl; le.kind = 0; le.start = 0; le.found = 0;
    ex_md_visit(e->md, last_nl > 0 ? last_nl - 1 : 0, last_nl, literal_end_cb, &le);
    if (!le.found) return 0;
    ls = ex_buffer_line_start(buf(e), ex_buffer_line_of_offset(buf(e), last_nl - 1));
    if (le.start >= ls) return 1;                                  /* the line above is the one that opened it: nothing closes it yet */
    n = ex_buffer_read(buf(e), ls, ln, last_nl - ls < sizeof ln - 1 ? last_nl - ls : sizeof ln - 1);
    ln[n] = 0;
    while (i < n && ln[i] == ' ' && i < 3) i++;
    switch (le.kind) {
    case EX_MD_CODE_BLOCK: return !(strncmp(ln + i, "```", 3) == 0 || strncmp(ln + i, "~~~", 3) == 0);
    case EX_MD_MATH_BLOCK: return strstr(ln, "$$") == NULL;
    case EX_MD_COMMENT_BLOCK: return strstr(ln, "%%") == NULL;
    default: return !(strncmp(ln, "---", 3) == 0 || strncmp(ln, "...", 3) == 0);
    }
}

/* Is the text at `off` (a caret) where Markdown has no meaning? A caret on the empty last line of a note that ends inside a fence, a math
 * block, a comment or a front matter that is not closed is inside it too: the span ends with the last line that has text (W4). */
static int offset_in_literal(ExEditor *e, size_t off) {
    size_t len = ex_buffer_size(buf(e)), from = off > 0 ? off - 1 : 0, to = off + 1 < len ? off + 1 : len;
    int in = 0;
    if (e->mode == EX_EDITOR_PLAIN) return 0;
    ensure_md(e);
    if (!e->md || !e->md_valid) return 0;
    ex_md_visit(e->md, from, to, literal_cb, &in);
    if (!in && off == len && len >= 2) {                      /* the empty last line: is the block above still open? */
        char c;
        if (ex_buffer_read(buf(e), len - 1, &c, 1) == 1 && c == '\n') in = literal_open_above(e, len - 1);
    }
    return in;
}
static int caret_in_literal(ExEditor *e) {
    return offset_in_literal(e, ex_doc_sel(e->doc, ex_doc_primary(e->doc)).head);
}
/* Any of the carets: the helpers that act on every cursor stay out when one of them is in such text. */
static int any_caret_in_literal(ExEditor *e) {
    size_t n = ex_doc_sel_count(e->doc), i;
    for (i = 0; i < n; i++) if (offset_in_literal(e, ex_doc_sel(e->doc, i).head)) return 1;
    return 0;
}
static int smart_on(const ExEditor *e) { return e->mode != EX_EDITOR_PLAIN && (e->smart.lists || e->smart.brackets || e->smart.markdown); }
void ex_editor_set_smart(ExEditor *e, const ExSmartOptions *o) { if (o) e->smart = *o; else memset(&e->smart, 0, sizeof e->smart); }

static void backspace_or_delete(ExEditor *e, ExRenderer *r, int forward, int word) {
    if (!forward && !word && !e->readonly && smart_on(e) && ex_doc_smart_backspace(e->doc, &e->smart, e->smart.markdown ? caret_in_literal(e) : 0)) { ensure_visible(e, r); return; }
    size_t n = ex_doc_sel_count(e->doc), i;
    if (e->readonly) return;
    Range *rg = malloc((n ? n : 1) * sizeof *rg);
    if (!rg) return;
    for (i = 0; i < n; i++) {
        ExSel s = ex_doc_sel(e->doc, i);
        if (s.anchor != s.head) { rg[i].a = lo(s); rg[i].b = hi(s); }
        else if (forward) { rg[i].a = s.head; rg[i].b = word ? word_move(e, s.head, 1) : next_boundary(e, s.head); }
        else { rg[i].b = s.head; rg[i].a = word ? word_move(e, s.head, -1) : prev_boundary(e, s.head); }
    }
    delete_ranges(e, r, rg, n);
    free(rg);
}

/* ---- link suggestions ---- */

void ex_editor_set_link_click(ExEditor *e, ExEditorLinkClickFn fn, void *user) { e->link_click = fn; e->link_click_user = user; }

void ex_editor_set_link_suggest(ExEditor *e, ExLinkSuggestFn fn, void *user) {
    if (e->link_fn == fn && e->link_user == user) return;       /* called every frame: it must not close an open list */
    e->link_fn = fn; e->link_user = user; e->link_open = 0;
}
int ex_editor_link_suggest_open(const ExEditor *e) { return e->link_fn && e->link_open; }
void ex_editor_set_link_format(ExEditor *e, ExLinkFormatFn fn, void *user) { e->link_fmt = fn; e->link_fmt_user = user; }

static void link_refresh(ExEditor *e) {
    ExSel p;
    char q[258];
    size_t n, off = 0;
    if (!e->link_fn || !e->link_open) return;
    p = ex_doc_sel(e->doc, ex_doc_primary(e->doc));
    if (ex_doc_sel_count(e->doc) != 1 || p.anchor != p.head || p.head < e->link_start || p.head - e->link_start >= sizeof q) { e->link_open = 0; return; }
    if (e->link_md) q[off++] = '\x02';
    n = ex_buffer_read(buf(e), e->link_start, q + off, p.head - e->link_start);
    q[off + n] = 0;
    if (strpbrk(q + off, e->link_md ? ")\r\n" : "]|\r\n")) { e->link_open = 0; return; }
    e->link_n = e->link_fn(e->link_user, q, e->link_items, 8);
    if (e->link_sel >= e->link_n) e->link_sel = 0;
}

static void link_accept(ExEditor *e, ExRenderer *r) {
    ExSel p = ex_doc_sel(e->doc, ex_doc_primary(e->doc));
    ExChange c;
    ExSel after;
    char ahead[2] = {0, 0}, text[900], ins[600];
    size_t k, from, cut;
    int whole = 0;
    if (e->link_sel >= e->link_n) { e->link_open = 0; return; }
    k = ex_buffer_read(buf(e), p.head, ahead, 2);
    snprintf(ins, sizeof ins, "%s", e->link_items[e->link_sel].insert);
    if (e->link_fmt && e->link_items[e->link_sel].kind) {                   /* the link the settings ask for (W8): a whole Markdown link, or the inside of a wikilink, or a destination */
        char made[600];
        if (e->link_fmt(e->link_fmt_user, &e->link_items[e->link_sel], made, sizeof made, &whole)) snprintf(ins, sizeof ins, "%s", made);
        else whole = 0;
        if (e->link_md) whole = 0;
    }
    from = e->link_start; cut = p.head - e->link_start;
    if (whole) {                                                             /* the two brackets typed and the pair the editor wrote with them go; the link replaces them all */
        from = e->link_start >= 2 ? e->link_start - 2 : e->link_start;
        cut = p.head - from + ((k == 2 && ahead[0] == ']' && ahead[1] == ']') ? 2 : 0);
        snprintf(text, sizeof text, "%s", ins);
        after.anchor = after.head = from + strlen(ins);
    } else {
        if (e->link_md) snprintf(text, sizeof text, "%s%s", ins, (k >= 1 && ahead[0] == ')') ? "" : ")");
        else snprintf(text, sizeof text, "%s%s", ins, (k == 2 && ahead[0] == ']' && ahead[1] == ']') ? "" : "]]");
        after.anchor = after.head = e->link_start + strlen(ins) + (e->link_md ? 1 : 2);
    }
    c.offset = from; c.remove_len = cut; c.text = text; c.text_len = strlen(text);
    e->link_open = 0;
    ex_doc_apply(e->doc, &c, 1, 0, &after, 1);
    ensure_visible(e, r);
}

/* ---- slash menu ---- */

void ex_editor_set_slash(ExEditor *e, ExSlashMenu *menu) { if (e->slash == menu) return; e->slash = menu; e->slash_open = 0; }
int ex_editor_slash_open(const ExEditor *e) { return e->slash && e->slash_open; }

/* The menu follows the text after the slash; it closes when the caret leaves it, when there are several cursors or
 * a selection, or when a space or line break is typed. */
static void slash_refresh(ExEditor *e) {
    ExSel p;
    char q[128], c;
    size_t n;
    if (!e->slash || !e->slash_open) return;
    p = ex_doc_sel(e->doc, ex_doc_primary(e->doc));
    if (ex_doc_sel_count(e->doc) != 1 || p.anchor != p.head || p.head <= e->slash_start || p.head - e->slash_start > sizeof q) { e->slash_open = 0; return; }
    if (ex_buffer_read(buf(e), e->slash_start, &c, 1) != 1 || c != '/') { e->slash_open = 0; return; }
    n = ex_buffer_read(buf(e), e->slash_start + 1, q, p.head - e->slash_start - 1);
    q[n] = 0;
    if (strpbrk(q, " \t\r\n")) { e->slash_open = 0; return; }
    ex_slash_set_query(e->slash, q);
}

static void slash_accept(ExEditor *e, ExRenderer *r) {
    ExSel p = ex_doc_sel(e->doc, ex_doc_primary(e->doc));
    const ExSlashItem *it = ex_slash_item(e->slash, ex_slash_selected(e->slash));
    ExChange c;
    ExSel after;
    if (!it || !it->available) return;                       /* a command that cannot run stays in the list, disabled */
    c.offset = e->slash_start; c.remove_len = p.head - e->slash_start; c.text = ""; c.text_len = 0;
    after.anchor = after.head = e->slash_start;
    e->slash_open = 0;
    ex_doc_apply(e->doc, &c, 1, 0, &after, 1);               /* the "/..." is removed, then the command works on the text as it was */
    ex_slash_run(e->slash);
    ensure_visible(e, r);
}

static void text_input_raw(ExEditor *e, const char *text, size_t len);
void ex_editor_text_input(ExEditor *e, const char *text, size_t len) {
    if (e->pe.on && pe_alive(e)) { ex_editor_text_input(e->pe.fe, text, len); pe_changed(e); return; }
    char *cell = NULL;
    size_t clen = 0;
    if (len && !e->readonly && e->blocks_on && e->mode == EX_EDITOR_LIVE) {     /* typed into a cell of a drawn table: no line break, no bare pipe (W5) */
        ECell ec;
        fold_sync(e);
        if (edit_cell_src(e, &ec)) cell = cell_text(text, len, &clen);
    }
    if (cell) { text_input_raw(e, cell, clen); free(cell); }
    else text_input_raw(e, text, len);
}
static void text_input_raw(ExEditor *e, const char *text, size_t len) {
    if (len == 0 || e->readonly) return;
    int ime = e->ime_active;                                       /* a commit that follows a composition is typed as it is (W4) */
    e->ime_active = 0;
    e->scroll_pend = 0.0f;
    e->composition[0] = 0;
    if (len == 1 && !ime && smart_on(e) && strchr("([{\")]}*_~=$`'", text[0]) && ex_doc_smart_type(e->doc, text, len, &e->smart, caret_in_literal(e))) { /* paired, wrapped or typed over */ }
    else ex_doc_replace_selections(e->doc, text, len, 1);
    e->last_vertical = 0;
    if (e->link_fn) {
        ExSel p = ex_doc_sel(e->doc, ex_doc_primary(e->doc));
        char before;
        if (!e->link_open && len == 1 && text[0] == '[' && ex_doc_sel_count(e->doc) == 1 && p.head >= 2 && ex_buffer_read(buf(e), p.head - 2, &before, 1) == 1 && before == '[') {
            e->link_open = 1; e->link_md = 0; e->link_start = p.head; e->link_sel = 0; e->link_n = 0;
        } else if (!e->link_open && len == 1 && text[0] == '(' && ex_doc_sel_count(e->doc) == 1 && p.head >= 2 && ex_buffer_read(buf(e), p.head - 2, &before, 1) == 1 && before == ']') {
            e->link_open = 1; e->link_md = 1; e->link_start = p.head; e->link_sel = 0; e->link_n = 0;   /* "](" : a Markdown link's address */
        }
        link_refresh(e);
    }
    if (e->slash) {
        ExSel p = ex_doc_sel(e->doc, ex_doc_primary(e->doc));
        if (!e->slash_open && len == 1 && text[0] == '/' && ex_doc_sel_count(e->doc) == 1 && p.head >= 1) {   /* at the start of a line or after a blank */
            char before;
            if (p.head == 1 || (ex_buffer_read(buf(e), p.head - 2, &before, 1) == 1 && (before == ' ' || before == '\t' || before == '\n'))) {
                e->slash_open = 1;
                e->slash_start = p.head - 1;
                ex_slash_set_query(e->slash, "");
            }
        } else slash_refresh(e);
    }
}

void ex_editor_set_composition(ExEditor *e, const char *utf8) {
    if (e->pe.on && pe_alive(e)) { ex_editor_set_composition(e->pe.fe, utf8); return; }
    size_t n = strlen(utf8);
    if (n >= sizeof e->composition) n = sizeof e->composition - 1;
    memcpy(e->composition, utf8, n);
    e->composition[n] = 0;
    if (n) e->ime_active = 1;                                       /* an empty one does not clear it: some systems send it before the commit */
}

const char *ex_editor_composition(const ExEditor *e) { return e->pe.on && pe_alive(e) ? ex_editor_composition(e->pe.fe) : e->composition; }

char *ex_editor_selected_text(ExEditor *e, size_t *len) {
    size_t n = ex_doc_sel_count(e->doc), i, total = 0, used = 0;
    char *out;
    for (i = 0; i < n; i++) { ExSel s = ex_doc_sel(e->doc, i); total += hi(s) - lo(s) + 1; }
    out = malloc(total + 1);
    if (!out) return NULL;
    for (i = 0; i < n; i++) {
        ExSel s = ex_doc_sel(e->doc, i);
        if (hi(s) == lo(s)) continue;
        if (used) out[used++] = '\n';
        used += ex_buffer_read(buf(e), lo(s), out + used, hi(s) - lo(s));
    }
    out[used] = 0;
    if (len) *len = used;
    return out;
}

static void paste(ExEditor *e, int plain) {
    char *text = NULL;
    if (e->readonly) return;
    if (!plain && e->html_fn && e->mode != EX_EDITOR_PLAIN) text = e->html_fn(e->html_user);   /* a web page becomes Markdown */
    if (!text) text = e->clip.get ? e->clip.get(e->clip.user) : NULL;
    size_t n = ex_doc_sel_count(e->doc), lines = 1, i, len;
    if (!text) { if (e->paste_hook) e->paste_hook(e->paste_user); return; }
    len = strlen(text);
    if (e->blocks_on && e->mode == EX_EDITOR_LIVE) {                           /* into a cell of a drawn table: one line, no bare pipe (W5) */
        ECell ec;
        fold_sync(e);
        if (edit_cell_src(e, &ec)) { size_t cl = 0; char *c = cell_text(text, len, &cl); if (c) { free(text); text = c; len = cl; } }
    }
    if (!plain && e->smart.links && e->mode != EX_EDITOR_PLAIN && ex_doc_sel_count(e->doc) == 1) {      /* a web address pasted over selected words makes them its link */
        ExSel s = ex_doc_sel(e->doc, 0);
        size_t a = lo(s), z = hi(s), tl = len;
        while (tl > 0 && (text[tl - 1] == '\n' || text[tl - 1] == '\r' || text[tl - 1] == ' ')) tl--;
        if (z > a && z - a < 2000 && tl > 8 && !memchr(text, ' ', tl) && !memchr(text, '\n', tl) &&
            (!strncmp(text, "http://", 7) || !strncmp(text, "https://", 8) || !strncmp(text, "mailto:", 7))) {
            char sel[2001], *md;
            size_t n = ex_buffer_read(buf(e), a, sel, z - a);
            if (!memchr(sel, '\n', n) && sel[0] != '[') {
                md = malloc(n + tl + 8);
                if (md) {
                    size_t w = 0;
                    ExChange c;
                    ExSel after;
                    md[w++] = '[';
                    memcpy(md + w, sel, n); w += n;
                    md[w++] = ']'; md[w++] = '(';
                    memcpy(md + w, text, tl); w += tl;
                    md[w++] = ')';
                    c.offset = a; c.remove_len = z - a; c.text = md; c.text_len = w;
                    after.anchor = after.head = a + w;
                    ex_doc_apply(e->doc, &c, 1, 0, &after, 1);
                    free(md); free(text);
                    return;
                }
            }
        }
    }
    for (i = 0; i < len; i++) if (text[i] == '\n') lines++;
    if (lines == n && n > 1 && text[len - 1] != '\n') { /* one line for each cursor */
        ExChange *ch = malloc(n * sizeof *ch);
        char *p = text;
        if (ch) {
            for (i = 0; i < n; i++) {
                ExSel s = ex_doc_sel(e->doc, i);
                char *nl = strchr(p, '\n');
                ch[i].offset = lo(s);
                ch[i].remove_len = hi(s) - lo(s);
                ch[i].text = p;
                ch[i].text_len = nl ? (size_t)(nl - p) : strlen(p);
                p = nl ? nl + 1 : p + strlen(p);
            }
            ex_doc_apply(e->doc, ch, n, 0, NULL, 0);
            free(ch);
        }
    } else {
        ex_doc_replace_selections(e->doc, text, len, 0);
    }
    free(text);
}

static void add_cursor_vertical(ExEditor *e, ExRenderer *r, int dir) {
    size_t n = ex_doc_sel_count(e->doc), nl = line_count(e);
    ExSel s = ex_doc_sel(e->doc, dir < 0 ? 0 : n - 1);
    size_t line = ex_buffer_line_of_offset(buf(e), s.head), target;
    float x = x_of(e, r, line, s.head);
    if (dir < 0 ? line == 0 : line + 1 >= nl) return;
    target = dir < 0 ? line - 1 : line + 1;
    ex_doc_add_cursor(e->doc, offset_at_x(e, r, target, x));
    sync_goal(e, ex_doc_sel_count(e->doc));
    ensure_visible(e, r);
}

/* The text of the lines the selections are on (with their line breaks), one range per line, merged; used by copy, cut
 * and delete for a caret with nothing selected. */
static size_t line_ranges(ExEditor *e, Range *rg) {
    size_t n = ex_doc_sel_count(e->doc), i;
    for (i = 0; i < n; i++) {
        ExSel s = ex_doc_sel(e->doc, i);
        size_t line = ex_buffer_line_of_offset(buf(e), s.head), st, en, nx;
        line_range(e, line, &st, &en, &nx);
        rg[i].a = st;
        rg[i].b = nx;
        if (nx == en && st > 0) rg[i].a = st - 1;                      /* the last line has no break of its own: take the one before it */
    }
    return n;
}

static int nothing_selected(ExEditor *e) {
    size_t n = ex_doc_sel_count(e->doc), i;
    for (i = 0; i < n; i++) { ExSel s = ex_doc_sel(e->doc, i); if (s.anchor != s.head) return 0; }
    return 1;
}

static void copy_or_cut(ExEditor *e, ExRenderer *r, int cut) {
    size_t len = 0, n = ex_doc_sel_count(e->doc), i;
    char *t;
    if (nothing_selected(e)) {                                          /* copy or cut the line (the paragraph) the caret is in */
        Range *rg = malloc((n ? n : 1) * sizeof *rg);
        size_t total = 0, used = 0;
        if (!rg) return;
        n = line_ranges(e, rg);
        for (i = 0; i < n; i++) total += rg[i].b - rg[i].a;
        t = malloc(total + n + 1);
        if (t) {
            for (i = 0; i < n; i++) {
                size_t got = ex_buffer_read(buf(e), rg[i].a, t + used, rg[i].b - rg[i].a);
                used += got;
            }
            t[used] = 0;
            if (used && e->clip.set) e->clip.set(e->clip.user, t);
            free(t);
        }
        if (cut && !e->readonly) delete_ranges(e, r, rg, n);
        free(rg);
        return;
    }
    t = ex_editor_selected_text(e, &len);
    if (t && len > 0 && e->clip.set) {
        e->clip.set(e->clip.user, t);
        if (cut && !e->readonly) backspace_or_delete(e, r, 0, 0);
    }
    free(t);
}

static void delete_to_line_edge(ExEditor *e, ExRenderer *r, int to_end) {
    size_t n = ex_doc_sel_count(e->doc), i;
    Range *rg;
    if (e->readonly) return;
    rg = malloc((n ? n : 1) * sizeof *rg);
    if (!rg) return;
    for (i = 0; i < n; i++) {
        ExSel s = ex_doc_sel(e->doc, i);
        size_t line = ex_buffer_line_of_offset(buf(e), s.head), st, en, nx;
        line_range(e, line, &st, &en, &nx);
        if (s.anchor != s.head) { rg[i].a = lo(s); rg[i].b = hi(s); }
        else if (to_end) { rg[i].a = s.head; rg[i].b = en; if (s.head == en && nx > en) rg[i].b = nx; }   /* at the end: the line break */
        else { rg[i].a = st; rg[i].b = s.head; if (s.head == st && st > 0) rg[i].a = st - 1; }
    }
    delete_ranges(e, r, rg, n);
    free(rg);
}

static void delete_lines(ExEditor *e, ExRenderer *r) {
    size_t n = ex_doc_sel_count(e->doc);
    Range *rg;
    if (e->readonly || !nothing_selected(e)) return;
    rg = malloc((n ? n : 1) * sizeof *rg);
    if (!rg) return;
    n = line_ranges(e, rg);
    {   /* one numbered item deleted: the numbers after it follow (W4) */
        ExListMark m;
        size_t line = 0;
        int numbered = 0;
        if (n == 1 && e->smart.lists && e->mode != EX_EDITOR_PLAIN) {
            line = ex_buffer_line_of_offset(buf(e), ex_doc_sel(e->doc, 0).head);
            numbered = ex_doc_list_probe(e->doc, line, &m);
        }
        delete_ranges(e, r, rg, n);
        if (numbered) ex_doc_list_removed(e->doc, line, &m);
    }
    free(rg);
}

void ex_editor_set_indent(ExEditor *e, int use_tabs, int indent_width) { e->fmt.use_tabs = use_tabs != 0; e->fmt.indent_width = indent_width < 1 ? 1 : indent_width > 16 ? 16 : indent_width; }
void ex_editor_format(ExEditor *e, ExFormat f) {
    if (e->readonly) return;
    ex_doc_format(e->doc, f, &e->fmt);
    e->last_vertical = 0;
}

void ex_editor_table(ExEditor *e, ExTableCmd c) {
    if (e->readonly) return;
    ex_doc_table(e->doc, c);
    e->last_vertical = 0;
}
int ex_editor_table_can(ExEditor *e, ExTableCmd c) { return !e->readonly && ex_doc_table_can(e->doc, c); }

void ex_editor_perform(ExEditor *e, ExRenderer *r, ExEditAction act, int extend) {
    if (e->pe.on && pe_alive(e)) { ex_editor_perform(e->pe.fe, r, act, extend); pe_changed(e); return; }
    if (cell_key(e, r, act, extend)) { ensure_visible(e, r); sync_goal(e, ex_doc_sel_count(e->doc)); return; }      /* the active cell of a drawn table (W5) */
    switch (act) {
    case EX_ACT_LEFT: move_horizontal(e, r, -1, 0, extend); break;
    case EX_ACT_RIGHT: move_horizontal(e, r, 1, 0, extend); break;
    case EX_ACT_WORD_LEFT: move_horizontal(e, r, -1, 1, extend); break;
    case EX_ACT_WORD_RIGHT: move_horizontal(e, r, 1, 1, extend); break;
    case EX_ACT_UP: move_vertical(e, r, -1, extend); break;
    case EX_ACT_DOWN: move_vertical(e, r, 1, extend); break;
    case EX_ACT_ADD_CURSOR_ABOVE: add_cursor_vertical(e, r, -1); break;
    case EX_ACT_ADD_CURSOR_BELOW: add_cursor_vertical(e, r, 1); break;
    case EX_ACT_PAGE_UP:
    case EX_ACT_PAGE_DOWN: {
        int lh = line_height_px(e, r), page = lh > 0 ? (int)(e->vh / (float)lh) - 1 : 10;
        if (page < 1) page = 1;
        move_vertical(e, r, act == EX_ACT_PAGE_UP ? -page : page, extend);
        break;
    }
    case EX_ACT_LINE_START: move_line_edge(e, r, 0, extend); break;
    case EX_ACT_LINE_END: move_line_edge(e, r, 1, extend); break;
    case EX_ACT_DOC_START: move_doc_edge(e, r, 0, extend); break;
    case EX_ACT_DOC_END: move_doc_edge(e, r, 1, extend); break;
    case EX_ACT_DELETE_BACK: backspace_or_delete(e, r, 0, 0); break;
    case EX_ACT_DELETE_FORWARD: backspace_or_delete(e, r, 1, 0); break;
    case EX_ACT_DELETE_WORD_BACK: backspace_or_delete(e, r, 0, 1); break;
    case EX_ACT_DELETE_WORD_FORWARD: backspace_or_delete(e, r, 1, 1); break;
    case EX_ACT_DELETE_TO_LINE_START: delete_to_line_edge(e, r, 0); break;
    case EX_ACT_DELETE_TO_LINE_END: delete_to_line_edge(e, r, 1); break;
    case EX_ACT_DELETE_LINE: delete_lines(e, r); break;
    case EX_ACT_NEWLINE:
        if (e->smart.lists && !e->readonly && e->mode != EX_EDITOR_PLAIN && ex_doc_smart_enter(e->doc, any_caret_in_literal(e))) { e->last_vertical = 0; ensure_visible(e, r); break; }
        ex_editor_text_input(e, "\n", 1); ensure_visible(e, r); break;
    case EX_ACT_TAB:                                                                   /* a list item moves in one level; anywhere else Tab types a tab */
        if (e->smart.lists && e->mode != EX_EDITOR_PLAIN && !e->readonly && ex_doc_smart_tab(e->doc, 0, &e->fmt)) { ensure_visible(e, r); break; }
        ex_editor_text_input(e, "\t", 1); break;
    case EX_ACT_BACKTAB:                                                               /* Shift+Tab: a list item moves out one level; elsewhere it does nothing */
        if (e->mode != EX_EDITOR_PLAIN && !e->readonly && ex_doc_smart_tab(e->doc, 1, &e->fmt)) ensure_visible(e, r);
        break;
    case EX_ACT_SIMPLIFY: {
        ExSel s = ex_doc_sel(e->doc, ex_doc_primary(e->doc));
        s.anchor = s.head;
        ex_doc_set_selections(e->doc, &s, 1);
        sync_goal(e, 1);
        break;
    }
    case EX_ACT_SELECT_ALL: { ExSel s; s.anchor = 0; s.head = ex_buffer_size(buf(e)); ex_doc_set_selections(e->doc, &s, 1); sync_goal(e, 1); break; }
    case EX_ACT_UNDO: if (!e->readonly) { ex_doc_undo(e->doc); ensure_visible(e, r); } break;
    case EX_ACT_REDO: if (!e->readonly) { ex_doc_redo(e->doc); ensure_visible(e, r); } break;
    case EX_ACT_COPY: copy_or_cut(e, r, 0); break;
    case EX_ACT_CUT: copy_or_cut(e, r, 1); break;
    case EX_ACT_PASTE: paste(e, 0); ensure_visible(e, r); break;
    case EX_ACT_PASTE_PLAIN: paste(e, 1); ensure_visible(e, r); break;      /* without formatting: the plain text only */
    case EX_ACT_BOLD: case EX_ACT_ITALIC: ex_editor_format(e, act == EX_ACT_BOLD ? EX_FMT_BOLD : EX_FMT_ITALIC); ensure_visible(e, r); break;
    default: break;
    }
    sync_goal(e, ex_doc_sel_count(e->doc));
}

void ex_editor_key(ExEditor *e, ExRenderer *r, ExKey key, int mods) {
    e->scroll_pend = 0.0f;
    if (key == EX_KEY_ESCAPE) e->ime_active = 0;                      /* a composition that was cancelled commits nothing */
    ExEditAction act;
    int extend;
    if (!e->font) return;
    if (e->pe.on && pe_key(e, r, key, mods)) return;                                   /* the edit box of a drawn property (W6b) */
    if (e->link_fn && e->link_open) {
        if (key == EX_KEY_UP && e->link_n) { e->link_sel = (e->link_sel + e->link_n - 1) % e->link_n; return; }
        if (key == EX_KEY_DOWN && e->link_n) { e->link_sel = (e->link_sel + 1) % e->link_n; return; }
        if ((key == EX_KEY_ENTER || key == EX_KEY_TAB) && e->link_n) { link_accept(e, r); return; }
        if (key == EX_KEY_ESCAPE) { e->link_open = 0; return; }
    }
    if (e->slash && e->slash_open) {
        if (key == EX_KEY_UP || key == EX_KEY_DOWN) { ex_slash_move(e->slash, key == EX_KEY_UP ? -1 : 1); return; }
        if (key == EX_KEY_ENTER || key == EX_KEY_TAB) { slash_accept(e, r); return; }
        if (key == EX_KEY_ESCAPE) { e->slash_open = 0; return; }
    }
#ifdef __APPLE__
    if (!ex_edit_action_for(key, mods, 1, &act, &extend)) return;
#else
    if (!ex_edit_action_for(key, mods, 0, &act, &extend)) return;
#endif
    ex_editor_perform(e, r, act, extend);
    slash_refresh(e);
    link_refresh(e);
}

/* ---- mouse ---- */

static size_t point_to_offset(ExEditor *e, ExRenderer *r, float x, float y) {
    int lh = line_height_px(e, r);
    long row = (long)floorf((y - e->vy + ts(e)) / (float)(lh > 0 ? lh : 1));
    size_t rows, line, seg, off;
    WrapLine w;
    geometry(e, r);
    rows = vrow_total(e);
    if (row < 0) row = 0;
    if ((size_t)row >= rows) row = (long)rows - 1;
    line = line_of_vrow(e, (size_t)row, &seg);
    if (e->nblk) {                                                      /* a click on a drawn block goes into its source: the properties at their first property, the others at the first line */
        int bi = blk_drawn_at(e, line);
        if (bi >= 0) return ex_buffer_line_start(buf(e), e->blk[bi].kind == BK_PROPS && e->blk[bi].first + 1 <= e->blk[bi].last ? e->blk[bi].first + 1 : e->blk[bi].first);
    }
    wrap_line(e, r, line, &w);
    if (seg >= w.n) seg = w.n - 1;
    off = offset_in_row(e, r, line, &w, seg, x - e->vx - (float)pad_e(e, r));
    wl_free(&w);
    return off;
}

static void word_bounds(ExEditor *e, size_t off, size_t *a, size_t *b) {
    size_t s = off, t = off;
    for (;;) { size_t p = prev_boundary(e, s); char c[8]; size_t used = 0, got; uint32_t cp;
        if (p == s) break;
        got = ex_buffer_read(buf(e), p, c, sizeof c); cp = got ? ex_utf8_decode(c, got, &used) : ' ';
        if (!is_word_cp(cp)) break;
        s = p; }
    for (;;) { size_t nx = next_boundary(e, t); char c[8]; size_t used = 0, got; uint32_t cp;
        if (nx == t) break;
        got = ex_buffer_read(buf(e), t, c, sizeof c); cp = got ? ex_utf8_decode(c, got, &used) : ' ';
        if (!is_word_cp(cp)) break;
        t = nx; }
    if (s == t) { t = next_boundary(e, off); s = off; } /* not on a word: select the character */
    *a = s; *b = t;
}

void ex_editor_rect_select(ExEditor *e, ExRenderer *r, float ax, float ay, float x, float y) {
    int lh = line_height_px(e, r);
    long ra, rb, k;
    size_t rows, n = 0;
    float xa = ax - e->vx - (float)pad_e(e, r), xb = x - e->vx - (float)pad_e(e, r), left, right;
    ExSel *sel;
    if (!e->font || lh <= 0) return;
    geometry(e, r);
    rows = vrow_total(e);
    ra = (long)floorf((ay - e->vy + ts(e)) / (float)lh);
    rb = (long)floorf((y - e->vy + ts(e)) / (float)lh);
    if (ra < 0) ra = 0;
    if (rb < 0) rb = 0;
    if ((size_t)ra >= rows) ra = (long)rows - 1;
    if ((size_t)rb >= rows) rb = (long)rows - 1;
    left = xa < xb ? xa : xb;
    right = xa < xb ? xb : xa;
    sel = malloc((size_t)(ra > rb ? ra - rb : rb - ra) * sizeof *sel + sizeof *sel);
    if (!sel) return;
    for (k = ra < rb ? ra : rb; k <= (ra > rb ? ra : rb); k++) {
        size_t seg, line = line_of_vrow(e, (size_t)k, &seg), o0, o1;
        WrapLine w;
        wrap_line(e, r, line, &w);
        if (seg >= w.n) seg = w.n - 1;
        o0 = offset_in_row(e, r, line, &w, seg, left); o1 = offset_in_row(e, r, line, &w, seg, right);
        wl_free(&w);
        sel[n].anchor = xa <= xb ? o0 : o1;
        sel[n].head = xa <= xb ? o1 : o0;
        n++;
    }
    ex_doc_set_selections(e->doc, sel, n);
    sync_goal(e, ex_doc_sel_count(e->doc));
    free(sel);
}

static int link_span_at(ExEditor *e, size_t off, size_t *from, size_t *to, int *embed);
static int sel_touches(const ExEditor *e, size_t from, size_t to);
static size_t task_box_at(ExEditor *e, ExRenderer *r, float x, float y);

void ex_editor_mouse(ExEditor *e, ExRenderer *r, ExMouse kind, float x, float y, int mods, int clicks) {
    size_t off;
    if (kind == EX_MOUSE_DOWN) e->scroll_pend = 0.0f;
    {   /* the scroll bar: press on its thumb to drag it, press beside it in the strip to jump there */
        float bx, by, bw, bh, range, track;
        if (kind == EX_MOUSE_DOWN && e->frame_w > 0 && x >= e->frame_x + e->frame_w - (float)ex_px(r, 16) && sb_geom(e, r, &bx, &by, &bw, &bh, &range, &track)) {
            e->sb_drag = 1;
            e->sb_grab = y >= by && y < by + bh ? y - by : bh / 2.0f;
            if (!(y >= by && y < by + bh) && track > 0) { e->scroll_y = (y - e->sb_grab - e->vy) / track * range; if (e->scroll_y < 0) e->scroll_y = 0; }
            return;
        }
        if (e->sb_drag) {
            if (kind == EX_MOUSE_UP) e->sb_drag = 0;
            else if (kind == EX_MOUSE_DRAG && sb_geom(e, r, &bx, &by, &bw, &bh, &range, &track) && track > 0) {
                e->scroll_y = (y - e->sb_grab - e->vy) / track * range;
                if (e->scroll_y < 0) e->scroll_y = 0;
                if (e->scroll_y > range) e->scroll_y = range;
            }
            return;
        }
    }
    if (!e->font) return;
    if (e->link_fn && e->link_open) {
        if (kind == EX_MOUSE_DOWN && e->link_n && x >= e->sp_x && x < e->sp_x + e->sp_w && y >= e->sp_y && e->sp_rowh > 0 && y < e->sp_y + e->sp_rowh * (float)e->link_n) {
            e->link_sel = (size_t)((y - e->sp_y) / e->sp_rowh);
            link_accept(e, r);
            return;
        }
        if (kind == EX_MOUSE_DOWN) e->link_open = 0;
    }
    if (e->slash && e->slash_open) {
        if (kind == EX_MOUSE_DOWN && x >= e->sp_x && x < e->sp_x + e->sp_w && y >= e->sp_y && e->sp_rowh > 0 && y < e->sp_y + e->sp_rowh * (float)e->sp_rows) {
            size_t row = e->sp_first + (size_t)((y - e->sp_y) / e->sp_rowh);
            ex_slash_select(e->slash, row);
            slash_accept(e, r);
            return;
        }
        if (kind == EX_MOUSE_DOWN) e->slash_open = 0;                       /* a click elsewhere closes it and is then an ordinary click */
    }
    if ((e->pe.on || e->nblk) && pe_mouse(e, r, kind, x, y, mods, clicks)) return;                   /* a press in the drawn properties, or the box of one (W6b) */
    if (e->nblk && e->blink && !(kind == EX_MOUSE_DOWN && in_active_cell(e, r, x, y))) {   /* a link or a card inside a drawn block takes the click, as in reading mode (not in the cell being edited) */
        if (kind == EX_MOUSE_DOWN && !(mods & EX_MOD_PRIMARY)) {
            ExReadingView *bv = block_view_at(e, r, x, y);
            if (bv && ex_readingview_mouse(bv, EX_MOUSE_DOWN, x, y)) { e->bcap = bv; return; }
        } else if (e->bcap) {
            ExReadingView *bv = e->bcap;
            if (kind == EX_MOUSE_UP) e->bcap = NULL;
            ex_readingview_mouse(bv, kind, x, y);
            return;
        }
    }
    if (e->cell_drag) {                                                                     /* a press in a cell of a drawn table: the drag stays in its text (W5) */
        if (kind == EX_MOUSE_DRAG) { cell_drag(e, r, x); return; }
        if (kind == EX_MOUSE_UP) { e->cell_drag = 0; return; }
    }
    if (kind == EX_MOUSE_DOWN && e->nblk && !(mods & (EX_MOD_PRIMARY | EX_MOD_ALT | EX_MOD_SHIFT)) && table_chrome_press(e, r, x, y)) return;   /* the Add row and Add column strips */
    if (kind == EX_MOUSE_DOWN && e->nblk && !(mods & (EX_MOD_PRIMARY | EX_MOD_ALT | EX_MOD_SHIFT)) && cell_press(e, r, x, y, clicks)) return;
    if (e->lp_pend) {                                                                      /* a press on a link in live preview (GitHub 4, 6): a click follows it, a drag selects */
        float dx = x - e->lp_x, dy = y - e->lp_y, slop = (float)ex_px(r, 4);
        if (kind == EX_MOUSE_UP) {
            e->lp_pend = 0;
            if (dx * dx + dy * dy <= slop * slop) e->link_click(e->link_click_user, e->lp_target, e->lp_heading, e->lp_block);
            return;
        }
        if (kind == EX_MOUSE_DRAG) {
            if (dx * dx + dy * dy <= slop * slop) return;
            e->lp_pend = 0; e->lp_skip = 1;                                                  /* it is a selection that starts where the press was */
            ex_editor_mouse(e, r, EX_MOUSE_DOWN, e->lp_x, e->lp_y, 0, 1);
            e->lp_skip = 0;
        }
    }
    if (kind == EX_MOUSE_DOWN && !e->lp_skip && e->mode == EX_EDITOR_LIVE && !(mods & (EX_MOD_PRIMARY | EX_MOD_ALT | EX_MOD_SHIFT)) && clicks == 1) {
        size_t task = task_box_at(e, r, x, y), ls, le;
        int embed = 0;
        if (task != (size_t)-1) {                                                          /* a click on a drawn task box flips it (GitHub 7) */
            if (ex_doc_toggle_task_at(e->doc, task)) { e->last_vertical = 0; return; }
        } else if (e->link_click && ex_editor_link_at(e, r, x, y, e->lp_target, sizeof e->lp_target, e->lp_heading, sizeof e->lp_heading, e->lp_block, sizeof e->lp_block)
                   && link_span_at(e, point_to_offset(e, r, x, y), &ls, &le, &embed) && !embed && !sel_touches(e, ls, le)) {
            e->lp_pend = 1; e->lp_x = x; e->lp_y = y;                                        /* followed on release; the caret stays where it was */
            return;
        }
    }
    if (kind == EX_MOUSE_DOWN && (mods & EX_MOD_PRIMARY) && e->link_click) {              /* Ctrl or Command and click on a link */
        char target[300], heading[200], block[100];
        if (ex_editor_link_at(e, r, x, y, target, sizeof target, heading, sizeof heading, block, sizeof block)) { e->link_click(e->link_click_user, target, heading, block); return; }
    }
    if (kind == EX_MOUSE_DOWN && x >= e->vx && x < e->vx + (float)gutter_px(r) && e->mode != EX_EDITOR_PLAIN) {   /* the gutter: fold or open */
        size_t row = (size_t)floorf((y - e->vy + ts(e)) / (float)line_height_px(e, r)), line;
        geometry(e, r);
        if (y >= e->vy && row < vrow_total(e)) {
            line = line_of_vrow(e, row, NULL);
            if (ex_editor_toggle_fold_at_line(e, line)) return;
        }
    }
    if (kind == EX_MOUSE_DOWN && (mods & EX_MOD_ALT) && (mods & EX_MOD_SHIFT)) { e->rect = 1; e->rect_x = x; e->rect_y = y; e->dragging = 0; ex_editor_rect_select(e, r, x, y, x, y); return; }
    if (e->rect) {
        if (kind == EX_MOUSE_DRAG) ex_editor_rect_select(e, r, e->rect_x, e->rect_y, x, y);
        else if (kind == EX_MOUSE_UP) e->rect = 0;
        ensure_visible(e, r);
        return;
    }
    off = point_to_offset(e, r, x, y);
    if (kind == EX_MOUSE_DOWN) {
        ExSel s;
        e->dragging = 1;
        e->drag_anchor = off;
        if (clicks >= 3) {
            size_t line = ex_buffer_line_of_offset(buf(e), off), st, en, nx;
            line_range(e, line, &st, &en, &nx);
            s.anchor = st; s.head = nx;
        } else if (clicks == 2) {
            word_bounds(e, off, &s.anchor, &s.head);
        } else if (mods & EX_MOD_SHIFT) {
            ExSel p = ex_doc_sel(e->doc, ex_doc_primary(e->doc));
            s.anchor = p.anchor; s.head = off;
        } else {
            s.anchor = s.head = off;
        }
        if (mods & EX_MOD_ALT) { /* add a cursor, keep the others */
            size_t n = ex_doc_sel_count(e->doc), i;
            ExSel *all = malloc((n + 1) * sizeof *all);
            if (all) {
                for (i = 0; i < n; i++) all[i] = ex_doc_sel(e->doc, i);
                all[n] = s;
                ex_doc_set_selections(e->doc, all, n + 1);
                free(all);
            }
        } else {
            ex_doc_set_selections(e->doc, &s, 1);
        }
        sync_goal(e, ex_doc_sel_count(e->doc));
    } else if (kind == EX_MOUSE_DRAG && e->dragging) {
        size_t n = ex_doc_sel_count(e->doc), i;
        ExSel *all = malloc(n * sizeof *all);
        if (all) {
            for (i = 0; i < n; i++) all[i] = ex_doc_sel(e->doc, i);
            all[ex_doc_primary(e->doc)].anchor = e->drag_anchor;
            all[ex_doc_primary(e->doc)].head = off;
            ex_doc_set_selections(e->doc, all, n);
            free(all);
        }
    } else if (kind == EX_MOUSE_UP) {
        e->dragging = 0;
    }
    ensure_visible(e, r);
}

void ex_editor_get_state(const ExEditor *e, int *line, int *column, float *scroll_y) {
    ExSel p = ex_doc_sel(e->doc, ex_doc_primary(e->doc));
    size_t l = ex_buffer_line_of_offset(ex_doc_buffer(e->doc), p.head);
    if (line) *line = (int)l;
    if (column) *column = (int)(p.head - ex_buffer_line_start(ex_doc_buffer(e->doc), l));
    if (scroll_y) *scroll_y = e->scroll_y;
}

void ex_editor_set_state(ExEditor *e, int line, int column, float scroll_y) {
    const ExBuffer *b = ex_doc_buffer(e->doc);
    size_t lines = ex_buffer_line_count(b), l = line < 0 ? 0 : (size_t)line, start, end, off;
    if (l >= lines) l = lines - 1;
    start = ex_buffer_line_start(b, l);
    end = l + 1 < lines ? ex_buffer_line_start(b, l + 1) : ex_buffer_size(b);
    off = start + (column < 0 ? 0 : (size_t)column);
    if (off > end) off = end;
    /* never between the bytes of one character: step back to the start of the grapheme */
    {
        size_t len, cand;
        char *t = line_text(e, l, &len);
        if (t) {
            size_t rel = off - start;
            if (rel > len) rel = len;
            cand = 0;
            while (cand < len) { size_t nx = ex_grapheme_next(t, len, cand); if (nx > rel || nx <= cand) break; cand = nx; }
            off = start + (rel == len ? len : cand);
            free(t);
        }
    }
    ex_doc_set_caret(e->doc, off);
    e->scroll_y = scroll_y < 0 ? 0 : scroll_y;
}

void ex_editor_drop_text(ExEditor *e, ExRenderer *r, float x, float y, const char *utf8, size_t len) {
    if (e->readonly || !utf8 || len == 0) return;
    ex_editor_mouse(e, r, EX_MOUSE_DOWN, x, y, 0, 1);
    ex_editor_mouse(e, r, EX_MOUSE_UP, x, y, 0, 1);
    ex_editor_text_input(e, utf8, len);
}

void ex_editor_scroll(ExEditor *e, float dy) {
    e->scroll_y += dy;
    if (e->scroll_y < 0) e->scroll_y = 0;
}
/* A turn of the wheel: the text glides to its place in a few frames (each takes a third of what is left) and does not jump. Typing, a key or a click ends it. */
void ex_editor_set_frame(ExEditor *e, float x, float w) { e->frame_x = x; e->frame_w = w; }

/* The scroll bar: a thin thumb at the right edge of the widget while the text is taller than the window. Returns 0 when there is none. */
static int sb_geom(ExEditor *e, ExRenderer *r, float *x, float *y, float *w, float *h, float *range_px, float *track) {
    int lh = line_height_px(e, r);
    float total, thumb, scrolled;
    if (e->vh <= 0 || e->frame_w <= 0 || !e->font) return 0;
    geometry(e, r);
    total = (float)vrow_total(e) * (float)lh + e->head;
    if (total <= e->vh + 1.0f) return 0;
    thumb = e->vh * e->vh / total;
    if (thumb < (float)ex_px(r, 28)) thumb = (float)ex_px(r, 28);
    if (thumb > e->vh) thumb = e->vh;
    scrolled = e->scroll_y < 0 ? 0 : e->scroll_y > total - e->vh ? total - e->vh : e->scroll_y;
    *w = (float)ex_px(r, 6);
    *x = e->frame_x + e->frame_w - *w - (float)ex_px(r, 3);
    *h = thumb;
    *y = e->vy + (total > e->vh ? scrolled / (total - e->vh) : 0.0f) * (e->vh - thumb);
    if (range_px) *range_px = total - e->vh;
    if (track) *track = e->vh - thumb;
    return 1;
}
void ex_editor_set_placeholder(ExEditor *e, const char *text) { snprintf(e->placeholder, sizeof e->placeholder, "%s", text ? text : ""); }
int ex_editor_placeholder_visible(const ExEditor *e) { return e->placeholder[0] && ex_buffer_size(buf(e)) == 0 && !e->composition[0] && e->mode != EX_EDITOR_PLAIN; }
void ex_editor_scroll_smooth(ExEditor *e, float dy) {
    e->scroll_pend += dy;
    ex_ui_request_frame();
}

/* ---- drawing ---- */

/* Where the character at an offset is drawn: its left edge, the top of its row and the row's height (for QA scripts that click on text: docs/QA.md). Not for the
 * cells of a drawn table or a block that is drawn as a picture (they are not drawn as source). */
void ex_editor_offset_point(ExEditor *e, ExRenderer *r, size_t off, float *x, float *y, float *h) {
    size_t line, seg;
    int lh;
    WrapLine wl;
    if (e->pe.on && pe_alive(e)) { ex_editor_offset_point(e->pe.fe, r, off, x, y, h); return; }
    lh = line_height_px(e, r);
    geometry(e, r);
    if (off > ex_buffer_size(buf(e))) off = ex_buffer_size(buf(e));
    line = ex_buffer_line_of_offset(buf(e), off);
    seg = seg_of(e, r, line, off, &wl);
    if (x) *x = e->vx + (float)pad_e(e, r) + x_of(e, r, line, off) - wl.x[seg];
    wl_free(&wl);
    if (y) *y = e->vy + (float)(vrow_of_line(e, line) + seg_row(e, line, seg)) * (float)lh - ts(e);
    if (h) *h = (float)lh;
}

void ex_editor_caret_rect(ExEditor *e, ExRenderer *r, float *x, float *y, float *w, float *h) {
    if (e->pe.on && pe_alive(e)) { ex_editor_caret_rect(e->pe.fe, r, x, y, w, h); return; }
    ExSel p;
    size_t line, seg = 0;
    int lh = line_height_px(e, r);
    float cx;
    WrapLine wl;
    geometry(e, r);
    {   /* in a cell of a drawn table the caret is in the cell's text (W5) */
        ECell ec;
        CellGeom g;
        if (edit_cell_src(e, &ec) && table_view_ok(e, ec.bi) && cell_geom(e, r, ec.bi, ec.line, ec.col, ex_doc_sel(e->doc, 0).head, &g)) {
            size_t off = ex_doc_sel(e->doc, 0).head, in = off > ec.c.s ? off - ec.c.s : 0;
            if (in > g.n) in = g.n;
            if (x) *x = g.tx + ex_text_measure(r, e->font, e->size, g.text, in);
            if (y) *y = g.wy;
            if (w) *w = (float)ex_px(r, 1.5f);
            if (h) *h = g.ch;
            return;
        }
    }
    p = ex_doc_sel(e->doc, ex_doc_primary(e->doc));
    line = ex_buffer_line_of_offset(buf(e), p.head);
    seg = seg_of(e, r, line, p.head, &wl);
    cx = e->vx + (float)pad_e(e, r) + x_of(e, r, line, p.head) - wl.x[seg];
    wl_free(&wl);
    if (x) *x = cx;
    if (y) *y = e->vy + (float)(vrow_of_line(e, line) + seg_row(e, line, seg)) * (float)lh - ts(e);
    if (w) *w = (float)ex_px(r, 1.5f);
    if (h) *h = (float)lh;
}

void ex_editor_stats(const ExEditor *e, ExEditorStats *out) { if (out) *out = e->stats; }
void ex_editor_set_wrap(ExEditor *e, int on) { if ((on != 0) != e->wrap) { e->wrap = on != 0; wrap_free_all(e); } }

/* The height of all the rows of the text, for a field that grows with what is typed into it (the title). Valid once the editor has been
 * laid out and drawn at its width: it answers with the rows of the last measure until then. */
float ex_editor_content_height(ExEditor *e, ExRenderer *r) {
    int lh;
    if (!e->font || e->vw <= 0.0f) return 0.0f;
    lh = line_height_px(e, r);
    geometry(e, r);
    return (float)(vrow_total(e) ? vrow_total(e) : 1) * (float)lh;
}

void ex_editor_set_mode(ExEditor *e, ExEditorMode mode) { e->mode = mode; e->md_valid = 0; e->blk_valid = 0; clear_cache(e); }
ExEditorMode ex_editor_mode(const ExEditor *e) { return e->mode; }

size_t ex_editor_line_display(ExEditor *e, ExRenderer *r, size_t line, char *out, size_t cap) {
    size_t n = 0, len, s, en, nx;
    LLine *l = layout_of(e, r, line, NULL, NULL);
    if (l) { n = ll_display(l, out, cap); layout_done(l); return n; }
    {
        char *t = line_text(e, line, &len);
        if (!t) { if (cap) out[0] = 0; return 0; }
        line_range(e, line, &s, &en, &nx);
        n = len < cap ? len : (cap ? cap - 1 : 0);
        if (cap) { memcpy(out, t, n); out[n] = 0; }
        free(t);
        return n;
    }
}

const struct ExMd *ex_editor_tokens(ExEditor *e) {
    if (e->mode == EX_EDITOR_PLAIN) return NULL;
    ensure_md(e);
    return e->md;
}

typedef struct LinkProbe { size_t off, start, end; int have; size_t ts, te, hs, he, bs, be; int ht, hh, hb; int kind; } LinkProbe;
static int link_probe(const ExMdSpan *sp, void *user) {
    LinkProbe *lp = user;
    if (!lp->have && (sp->kind == EX_MD_WIKILINK || sp->kind == EX_MD_EMBED || sp->kind == EX_MD_LINK || sp->kind == EX_MD_IMAGE || sp->kind == EX_MD_AUTOLINK) && lp->off >= sp->start && lp->off < sp->end) {
        lp->have = 1; lp->kind = (int)sp->kind; lp->start = sp->start; lp->end = sp->end;
        if (sp->kind == EX_MD_AUTOLINK) { lp->ht = 1; lp->ts = sp->start; lp->te = sp->end; }   /* a bare address, or one in <>: its text is its target (the <> are cut below) */
    }
    else if (lp->have && sp->parent_start == lp->start) {
        if ((sp->kind == EX_MD_LINK_TARGET || sp->kind == EX_MD_LINK_DEST) && !lp->ht) { lp->ht = 1; lp->ts = sp->start; lp->te = sp->end; }
        else if (sp->kind == EX_MD_LINK_HEADING) { lp->hh = 1; lp->hs = sp->start; lp->he = sp->end; }
        else if (sp->kind == EX_MD_LINK_BLOCK) { lp->hb = 1; lp->bs = sp->start; lp->be = sp->end; }
    }
    return 0;
}

/* The link at a text offset, as ex_editor_link_at gives it for a point. */
static int link_at_off(ExEditor *e, size_t off, char *target, size_t tcap, char *heading, size_t hcap, char *block, size_t bcap) {
    LinkProbe lp;
    size_t len;
    memset(&lp, 0, sizeof lp);
    if (!e->font || e->mode == EX_EDITOR_PLAIN) return 0;
    ensure_md(e);
    lp.off = off;
    len = ex_buffer_size(buf(e));
    ex_md_visit(e->md, lp.off > 0 ? lp.off - 1 : 0, lp.off + 1 < len ? lp.off + 1 : len, link_probe, &lp);
    if (lp.have && lp.end > lp.start) ex_md_visit(e->md, lp.start, lp.end, link_probe, &lp);       /* the parts of the whole link, not only the one at the point: the heading of a link whose target was clicked */
    if (!lp.have || (!lp.ht && !lp.hh && !lp.hb)) return 0;                      /* `[[#Heading]]` has no target: a place in this very note (ISSUES 119 i) */
    {
        size_t n = lp.ht ? lp.te - lp.ts : 0, k;
        if (n >= tcap) n = tcap - 1;
        k = lp.ht ? ex_buffer_read(buf(e), lp.ts, target, n) : 0; target[k] = 0;
        if (lp.kind == EX_MD_AUTOLINK && k >= 2 && target[0] == '<' && target[k - 1] == '>') { memmove(target, target + 1, k - 2); target[k - 2] = 0; }
        if (lp.kind == EX_MD_AUTOLINK && target[0] && !strstr(target, "://") && strchr(target, '@') && strncmp(target, "mailto:", 7) && strlen(target) + 8 < tcap) {   /* <a@b.c> is an e-mail address */
            memmove(target + 7, target, strlen(target) + 1); memcpy(target, "mailto:", 7);
        }
        heading[0] = 0; block[0] = 0;
        if (lp.hh) { n = lp.he - lp.hs; if (n >= hcap) n = hcap - 1; k = ex_buffer_read(buf(e), lp.hs, heading, n); heading[k] = 0; }
        if (lp.hb) { n = lp.be - lp.bs; if (n >= bcap) n = bcap - 1; k = ex_buffer_read(buf(e), lp.bs, block, n); block[k] = 0; }
    }
    return target[0] != 0 || (!lp.ht && (heading[0] || block[0]));   /* a web address too (2026-12-10): the application opens it in the browser */
}

int ex_editor_link_at(ExEditor *e, ExRenderer *r, float x, float y, char *target, size_t tcap, char *heading, size_t hcap, char *block, size_t bcap) {
    if (!e->font || e->mode == EX_EDITOR_PLAIN || x < e->vx || y < e->vy || x >= e->vx + e->vw || y >= e->vy + e->vh) return 0;
    ensure_md(e);
    return link_at_off(e, point_to_offset(e, r, x, y), target, tcap, heading, hcap, block, bcap);
}

/* The whole link (or embed) at a text offset: its first and last byte, and whether it is an embed or a picture. */
static int link_span_at(ExEditor *e, size_t off, size_t *from, size_t *to, int *embed) {
    LinkProbe lp;
    size_t len;
    memset(&lp, 0, sizeof lp);
    if (!e->font || e->mode == EX_EDITOR_PLAIN) return 0;
    ensure_md(e);
    lp.off = off;
    len = ex_buffer_size(buf(e));
    ex_md_visit(e->md, off > 0 ? off - 1 : 0, off + 1 < len ? off + 1 : len, link_probe, &lp);
    if (!lp.have) return 0;
    *from = lp.start; *to = lp.end; *embed = lp.kind == EX_MD_EMBED || lp.kind == EX_MD_IMAGE;
    return 1;
}

/* Whether a caret or selection touches the bytes from..to (inclusive): the link there is shown as its source, and a click edits it instead of following it. */
static int sel_touches(const ExEditor *e, size_t from, size_t to) {
    size_t i, n = ex_doc_sel_count(e->doc);
    for (i = 0; i < n; i++) {
        ExSel s = ex_doc_sel(e->doc, i);
        size_t a = s.anchor < s.head ? s.anchor : s.head, b = s.anchor < s.head ? s.head : s.anchor;
        if (a <= to && b >= from) return 1;
    }
    return 0;
}

typedef struct TaskProbe { size_t off, box; int have; } TaskProbe;
static int task_probe(const ExMdSpan *sp, void *user) {
    TaskProbe *t = user;
    if (sp->kind == EX_MD_TASK && t->off >= sp->start && t->off <= sp->end) { t->have = 1; t->box = sp->start; return 1; }
    return 0;
}

/* The `[` of the task box drawn under a point in live preview, or (size_t)-1. A box is drawn only on a line no caret touches; on the caret's line the source shows and a click edits it. */
static size_t task_box_at(ExEditor *e, ExRenderer *r, float x, float y) {
    TaskProbe t;
    size_t off, len, line, ls, le, nx;
    if (e->mode != EX_EDITOR_LIVE || e->readonly || x < e->vx || y < e->vy || x >= e->vx + e->vw || y >= e->vy + e->vh) return (size_t)-1;
    ensure_md(e);
    off = point_to_offset(e, r, x, y);
    line = ex_buffer_line_of_offset(buf(e), off);
    line_range(e, line, &ls, &le, &nx);
    if (sel_touches(e, ls, nx)) return (size_t)-1;
    len = ex_buffer_size(buf(e));
    memset(&t, 0, sizeof t);
    t.off = off;
    ex_md_visit(e->md, off > 0 ? off - 1 : 0, off + 1 < len ? off + 1 : len, task_probe, &t);
    return t.have ? t.box : (size_t)-1;
}

static size_t misspelled_in_line(ExEditor *e, size_t st, size_t en, size_t out_s[], size_t out_e[], size_t max);

/* Draws one line in source mode or live preview from its layout. */
static void draw_layout_line(ExEditor *e, ExRenderer *r, const ExTheme *t, size_t line, size_t nl, float y, int lh, const ExFontMetrics *fm,
                             int focused, int blink_on, ExColor sel_c, ExColor cur_c, ExColor comp_c, const WrapLine *wl, size_t seg) {
    size_t st, en, nx, si, nsel = ex_doc_sel_count(e->doc), i, ss, se;
    LLine *ll = layout_of(e, r, line, &st, &en);
    float text_left = e->vx + (float)pad_e(e, r), left, segx = wl->x[seg];
    int base_ascent = fm->ascent, last = seg + 1 == wl->n, wrapped = wl->n > 1;
    if (!ll) return;
    line_range(e, line, &st, &en, &nx);
    ss = wl->start[seg];                                  /* this row shows the bytes ss..se of the line */
    se = last ? en : wl->start[seg + 1];
    left = text_left - segx;
    if (ll->callout) {                                   /* a tint behind a callout's lines */
        ExColor c = ex_theme_color(t, (ExColorToken)(EX_COLOR_CALLOUT_NOTE + (ll->callout - 1 < EX_CALLOUT_COUNT ? ll->callout - 1 : 0)));
        c.a = 34;
        ex_fill_rect(r, e->vx, y, e->vw, (float)lh, c);
    } else if (ll->code) {
        ex_fill_rect(r, e->vx, y, e->vw, (float)lh, ex_theme_color(t, EX_COLOR_CODE_BACKGROUND));
    }
    if (wrapped) {                                        /* the row shows its part of the line: nothing of the other rows reaches it */
        float cy0 = y > e->vy ? y : e->vy, cy1 = y + (float)lh < e->vy + e->vh ? y + (float)lh : e->vy + e->vh;
        if (cy1 > cy0) ex_set_clip(r, (int)text_left, (int)cy0, (int)ceilf(wrap_avail(e, r) + (float)ex_px(r, 2)), (int)ceilf(cy1 - cy0));
    }
    for (si = 0; si < e->nhl; si++) {                   /* find matches behind the selection */
        size_t ms = e->hl[si].s > ss ? e->hl[si].s : ss, me = e->hl[si].e < se ? e->hl[si].e : se;
        if (me <= ms) continue;
        ex_fill_rect(r, left + ll_x_of(ll, ms), y, ll_x_of(ll, me) - ll_x_of(ll, ms), (float)lh, ex_theme_color(t, EX_COLOR_HIGHLIGHT));
    }
    /* selections behind the text */
    for (si = 0; si < nsel; si++) {
        ExSel s = ex_doc_sel(e->doc, si);
        size_t a = lo(s), b = hi(s), la, lb;
        float x0, x1;
        if (a == b || b <= ss || (last ? (a > en && a >= nx) : a >= se)) continue;
        la = a > ss ? a : ss;
        lb = b < se ? b : se;
        x0 = ll_x_of(ll, la);
        x1 = ll_x_of(ll, lb);
        if (x1 < x0) { float tmp = x0; x0 = x1; x1 = tmp; }
        if (b > en && line + 1 < nl && last) x1 += (float)ex_px(r, 6);
        ex_fill_rect(r, left + x0, y, x1 - x0, (float)lh, sel_c);
    }
    if (ll->rule) {
        ExColor c = ex_theme_color(t, EX_COLOR_BORDER);
        ex_fill_rect(r, left, y + (float)lh / 2.0f, e->vw - (float)pad_e(e, r) - (float)ex_px(r, 8), (float)ex_px(r, 1.5f), c);
    }
    for (i = 0; i < ll->n; i++) {
        LRun *run = &ll->runs[i];
        float x = left + run->x, rw = run->w;
        const char *rtext = run->text;
        size_t rlen = run->tlen;
        if (run->kind == LRUN_HIDDEN) continue;
        if (wrapped && (run->e <= ss || run->s >= se)) continue;        /* a run of another row */
        if (wrapped && run->kind == LRUN_TEXT && run->shaped && run->tlen == run->e - run->s && (run->s < ss || run->e > se)) {
            size_t a = run->s > ss ? run->s : ss, b = run->e < se ? run->e : se;        /* the part of a long run that is in this row */
            float xa = ex_shaped_x_for_offset(&run->sh, a - run->s, run->tlen), xb = ex_shaped_x_for_offset(&run->sh, b - run->s, run->tlen);
            if (xb < xa) { float tmp = xa; xa = xb; xb = tmp; }
            x = left + run->x + xa; rw = xb - xa; rtext = run->text + (a - run->s); rlen = b - a;
        }
        if (run->bg >= 0 && rw > 0) ex_fill_rect(r, x, y, rw, (float)lh, ex_theme_color(t, (ExColorToken)run->bg));
        if (run->kind == LRUN_TEXT || run->kind == LRUN_SUBST) {
            ExFontMetrics m;
            ExColor col = ex_theme_color(t, (ExColorToken)run->fg);
            float ty = y + (float)(lh - fm->line_height) / 2.0f;
            if (ex_text_metrics(r, run->font, run->size, &m) == 0) ty += (float)(base_ascent - m.ascent);
            ex_text_draw(r, run->font, run->size, x, ty, rtext, rlen, col);
            if (run->flags & LF_UNDERLINE) ex_fill_rect(r, x, y + (float)(lh + fm->line_height) / 2.0f - (float)ex_px(r, 1), rw, (float)ex_px(r, 1), col);
            if (run->flags & LF_STRIKE) ex_fill_rect(r, x, y + (float)lh / 2.0f, rw, (float)ex_px(r, 1), col);
        } else if (run->kind == LRUN_MATH && run->math) {                   /* an inline equation, on the baseline of the text */
            float base = y + (float)(lh - fm->line_height) / 2.0f + (float)base_ascent;
            ex_math_draw(r, run->math, run->size, x + run->size * 0.05f * ex_renderer_scale(r), base, ex_theme_color(t, (ExColorToken)run->fg));
        } else if (run->kind == LRUN_BAR) {
            ex_fill_rect(r, x + run->w * 0.3f, y, (float)ex_px(r, 3), (float)lh, ex_theme_color(t, (ExColorToken)run->fg));
        } else if (run->kind == LRUN_CHECKBOX) {
            float side = (float)fm->line_height * 0.7f, bx = x + (run->w - side) / 2.0f, by = y + ((float)lh - side) / 2.0f, th = (float)ex_px(r, 1.5f);
            ExColor col = ex_theme_color(t, (ExColorToken)run->fg);
            ex_fill_rect(r, bx, by, side, th, col);
            ex_fill_rect(r, bx, by + side - th, side, th, col);
            ex_fill_rect(r, bx, by, th, side, col);
            ex_fill_rect(r, bx + side - th, by, th, side, col);
            if (run->checked) ex_fill_rect(r, bx + side * 0.25f, by + side * 0.25f, side * 0.5f, side * 0.5f, col);
        }
    }
    if (e->spell) {                                                      /* wavy lines under unknown words */
        size_t ms[64], me[64], k, nm = misspelled_in_line(e, st, en, ms, me, 64);
        ExColor ec = ex_theme_color(t, EX_COLOR_ERROR);
        ExSel pr = ex_doc_sel(e->doc, ex_doc_primary(e->doc));
        for (k = 0; k < nm; k++) {
            float x0, x1, x, by, step = (float)ex_px(r, 2);
            int odd = 0;
            if (focused && pr.head >= ms[k] && pr.head <= me[k]) continue;   /* the word being typed is left alone */
            x0 = left + ll_x_of(ll, ms[k]);
            x1 = left + ll_x_of(ll, me[k]);
            by = y + (float)(lh + fm->line_height) / 2.0f - (float)ex_px(r, 2);
            for (x = x0; x < x1; x += step, odd ^= 1) ex_fill_rect(r, x, by + (odd ? (float)ex_px(r, 1.5f) : 0.0f), x + step > x1 ? x1 - x : step, (float)ex_px(r, 1), ec);
        }
    }
    /* carets and the IME composition */
    for (si = 0; si < nsel; si++) {
        ExSel s = ex_doc_sel(e->doc, si);
        float cx;
        if (s.head < ss) continue;
        if (last) { if (s.head > en || !(s.head < nx || line + 1 == nl)) continue; }
        else if (s.head >= se) continue;
        cx = left + ll_x_of(ll, s.head);
        if (si == ex_doc_primary(e->doc) && e->composition[0]) {
            float ty = y + (float)(lh - fm->line_height) / 2.0f;
            float w = ex_text_draw(r, e->font, e->size, cx, ty, e->composition, strlen(e->composition), comp_c);
            ex_fill_rect(r, cx, y + (float)lh - (float)ex_px(r, 2), w, (float)ex_px(r, 1), comp_c);
            cx += w;
        }
        if (focused && blink_on) ex_fill_rect(r, cx, y, (float)ex_px(r, 1.5f), (float)lh, cur_c);
    }
    if (wrapped) ex_set_clip(r, (int)e->vx, (int)e->vy, (int)e->vw, (int)e->vh);
    layout_done(ll);
}

void ex_editor_set_find(ExEditor *e, struct ExFind *find) { e->find = find; }

void ex_editor_select(ExEditor *e, ExRenderer *r, size_t a, size_t b) {
    ExSel s;
    size_t size = ex_buffer_size(buf(e));
    s.anchor = a > size ? size : a;
    s.head = b > size ? size : b;
    ex_doc_set_selections(e->doc, &s, 1);
    sync_goal(e, 1);
    ensure_visible(e, r);
}

/* The matches of the find pattern in the lines first..last (screen lines), by byte range, for drawing. */
static void collect_matches(ExEditor *e, size_t first_line, size_t last_line) {
    size_t from, to, len, pos, s, en;
    char *text;
    e->nhl = 0;
    if (!e->find || first_line >= line_count(e)) return;
    if (last_line >= line_count(e)) last_line = line_count(e) - 1;
    from = ex_buffer_line_start(buf(e), first_line);
    to = last_line + 1 < line_count(e) ? ex_buffer_line_start(buf(e), last_line + 1) : ex_buffer_size(buf(e));
    text = malloc(to - from + 1);
    if (!text) return;
    len = ex_buffer_read(buf(e), from, text, to - from);
    pos = 0;
    while (pos <= len && ex_find_next(e->find, text, len, pos, &s, &en) == EX_FIND_MATCH && e->nhl < 2000) {
        if (e->nhl == e->caphl) {
            size_t nc = e->caphl ? e->caphl * 2 : 64;
            void *p = realloc(e->hl, nc * sizeof *e->hl);
            if (!p) break;
            e->hl = p;
            e->caphl = nc;
        }
        if (en > s) { e->hl[e->nhl].s = from + s; e->hl[e->nhl].e = from + en; e->nhl++; }
        pos = en > s ? en : s + 1;
    }
    free(text);
}

/* ---- spell check ---- */

void ex_editor_set_spell(ExEditor *e, ExSpell *spell) { if (e->spell != spell) { e->spell = spell; memset(e->scache, 0, sizeof e->scache); } }
void ex_editor_spell_changed(ExEditor *e) { memset(e->scache, 0, sizeof e->scache); }

static int word_ok(ExEditor *e, const char *w, size_t n) {
    unsigned long h = 1469598103934665603ul;
    size_t i;
    if (n >= 32) return ex_spell_check(e->spell, w, n);
    for (i = 0; i < n; i++) { h ^= (unsigned char)w[i]; h *= 1099511628211ul; }
    i = h & 255;
    if (e->scache[i].ok != 0 && e->scache[i].h == h && strlen(e->scache[i].w) == n && memcmp(e->scache[i].w, w, n) == 0) return e->scache[i].ok > 0;
    e->scache[i].h = h;
    memcpy(e->scache[i].w, w, n);
    e->scache[i].w[n] = 0;
    e->scache[i].ok = ex_spell_check(e->spell, w, n) ? 1 : -1;
    return e->scache[i].ok > 0;
}

typedef struct SkipCtx { size_t s[64], e[64]; size_t n; } SkipCtx;
static int skip_span(const ExMdSpan *sp, void *user) {
    SkipCtx *c = user;
    switch (sp->kind) {
    case EX_MD_FRONTMATTER: case EX_MD_CODE_BLOCK: case EX_MD_CODE_SPAN: case EX_MD_MATH_BLOCK: case EX_MD_MATH_INLINE: case EX_MD_LINK_DEST:
    case EX_MD_AUTOLINK: case EX_MD_TAG: case EX_MD_LINK_TARGET: case EX_MD_LINK_BLOCK: case EX_MD_LINK_HEADING: case EX_MD_EMBED: case EX_MD_IMAGE:
    case EX_MD_HTML_INLINE: case EX_MD_HTML_BLOCK: case EX_MD_BLOCK_ID: case EX_MD_FOOTNOTE_REF: case EX_MD_COMMENT_INLINE: case EX_MD_COMMENT_BLOCK:
        if (c->n < 64) { c->s[c->n] = sp->start; c->e[c->n] = sp->end; c->n++; }
        break;
    default: break;
    }
    return 0;
}

/* The misspelled words of a line as byte ranges (offsets in the document), skipping what is not prose. */
static size_t misspelled_in_line(ExEditor *e, size_t st, size_t en, size_t out_s[], size_t out_e[], size_t max) {
    char tb[1024];
    size_t len, pos = 0, ws, we, n = 0, i;
    SkipCtx sk;
    if (!e->spell || !e->md || en <= st) return 0;
    len = ex_buffer_read(buf(e), st, tb, en - st < sizeof tb ? en - st : sizeof tb);
    sk.n = 0;
    ex_md_visit(e->md, st, en, skip_span, &sk);
    while (n < max && ex_words_next(tb, len, &pos, &ws, &we)) {
        int skip = 0;
        for (i = 0; i < sk.n; i++) if (st + ws < sk.e[i] && st + we > sk.s[i]) { skip = 1; break; }
        if (skip || we - ws < 2) continue;
        if (!word_ok(e, tb + ws, we - ws)) { out_s[n] = st + ws; out_e[n] = st + we; n++; }
    }
    return n;
}

int ex_editor_word_at_caret(ExEditor *e, size_t *start, size_t *end) {
    ExSel p = ex_doc_sel(e->doc, ex_doc_primary(e->doc));
    size_t line = ex_buffer_line_of_offset(buf(e), p.head), st, en, nx, len, pos = 0, ws, we;
    char tb[1024];
    line_range(e, line, &st, &en, &nx);
    len = ex_buffer_read(buf(e), st, tb, en - st < sizeof tb ? en - st : sizeof tb);
    while (ex_words_next(tb, len, &pos, &ws, &we))
        if (st + ws <= p.head && p.head <= st + we) { *start = st + ws; *end = st + we; return 1; }
    return 0;
}

int ex_editor_context_at(ExEditor *e, ExRenderer *r, float x, float y, int pointer, ExEditorContext *c) {
    size_t off, i, n;
    if (!c) return 0;
    memset(c, 0, sizeof *c);
    if (!e || !e->font) return 0;
    c->readonly = ex_editor_readonly(e);
    n = ex_doc_sel_count(e->doc);
    if (pointer) {
        int inside = 0;
        ExSel keep = ex_doc_sel(e->doc, 0);
        if (n == 1 && !e->readonly && e->blocks_on && e->mode == EX_EDITOR_LIVE && cell_press(e, r, x, y, 1)) {   /* a cell of a drawn table: the caret goes into the cell under the pointer, as a spreadsheet selects it */
            size_t a = keep.anchor < keep.head ? keep.anchor : keep.head, b = keep.anchor < keep.head ? keep.head : keep.anchor;
            e->cell_drag = 0;
            off = ex_doc_sel(e->doc, 0).head;
            if (a != b && off >= a && off <= b) ex_doc_set_selections(e->doc, &keep, 1);   /* a right click on the selected text keeps it */
            else ex_doc_seal(e->doc);
            n = 1;
            goto picked;
        }
        if (e->blocks_on && e->mode == EX_EDITOR_LIVE && e->nblk && y >= e->vy && y < e->vy + e->vh) {   /* a drawn block (an equation, a diagram, a picture,
            the properties): the menu is for it as it is, the caret stays where it was, so the block is not turned back into its source (ISSUES 100) */
            int lh = line_height_px(e, r);
            long row;
            geometry(e, r);
            row = (long)floorf((y - e->vy + ts(e)) / (float)(lh > 0 ? lh : 1));
            if (row >= 0 && (size_t)row < vrow_total(e) && blk_drawn_at(e, line_of_vrow(e, (size_t)row, NULL)) >= 0) {
                off = ex_doc_sel(e->doc, ex_doc_primary(e->doc)).head;
                goto picked;
            }
        }
        off = point_to_offset(e, r, x, y);
        for (i = 0; i < n; i++) {
            ExSel s = ex_doc_sel(e->doc, i);
            size_t a = s.anchor < s.head ? s.anchor : s.head, b = s.anchor < s.head ? s.head : s.anchor;
            if (a != b && off >= a && off <= b) inside = 1;
        }
        if (!inside) { ExSel s; s.anchor = s.head = off; ex_doc_seal(e->doc); ex_doc_set_selections(e->doc, &s, 1); sync_goal(e, 1); n = 1; }
    } else {
        off = ex_doc_sel(e->doc, ex_doc_primary(e->doc)).head;
    }
picked:
    for (i = 0; i < n; i++) { ExSel s = ex_doc_sel(e->doc, i); if (s.anchor != s.head) c->has_selection = 1; }
    if (e->spell && e->mode != EX_EDITOR_PLAIN) {
        size_t st, en, nx, ms[64], me[64], k, nm;
        ensure_md(e);
        line_range(e, ex_buffer_line_of_offset(buf(e), off), &st, &en, &nx);
        nm = misspelled_in_line(e, st, en, ms, me, 64);
        for (k = 0; k < nm; k++)
            if (ms[k] <= off && off <= me[k] && me[k] - ms[k] < sizeof c->word) {
                c->misspelled = 1; c->word_start = ms[k]; c->word_end = me[k];
                ex_buffer_read(buf(e), ms[k], c->word, me[k] - ms[k]);
                c->word[me[k] - ms[k]] = 0;
                break;
            }
    }
    c->has_link = link_at_off(e, off, c->target, sizeof c->target, c->heading, sizeof c->heading, c->block, sizeof c->block);
    return 1;
}

/* The fold marker of a header line: a triangle in the gutter (pointing right when folded, down when open; open ones only
 * show on the caret's line), and three dots after the text of a folded header. */
/* Line numbers (the first row of a line) and indent guides (a thin line for each level of indentation a line has). */
/* The number of a line in the gutter, in the row whose top is y. */
static void draw_number(ExEditor *e, ExRenderer *r, const ExTheme *t, size_t line, float y, int lh, int caret_line) {
    char num[24];
    ExFontMetrics fm;
    float w;
    int n = snprintf(num, sizeof num, "%zu", line + 1);
    if (n > 0 && !ex_font_metrics(e->font, line_px(e, r), &fm)) {
        w = ex_text_measure(r, e->font, e->size, num, (size_t)n);
        ex_text_draw(r, e->font, e->size, e->vx + (float)gutter_px(r) + (float)numbers_px(e, r) - (float)ex_px(r, 6) - w, y + (float)(lh - fm.line_height) / 2.0f, num, (size_t)n,
                     ex_theme_color(t, caret_line ? EX_COLOR_TEXT_MUTED : EX_COLOR_TEXT_FAINT));
    }
}
static void draw_extras(ExEditor *e, ExRenderer *r, const ExTheme *t, size_t line, float y, int lh, int caret_line, size_t seg) {
    if (seg != 0) return;
    if (e->line_numbers) {
        char num[24];
        ExFontMetrics fm;
        float w;
        int n = snprintf(num, sizeof num, "%zu", line + 1);
        if (n > 0 && !ex_font_metrics(e->font, line_px(e, r), &fm)) {
            w = ex_text_measure(r, e->font, e->size, num, (size_t)n);
            ex_text_draw(r, e->font, e->size, e->vx + (float)gutter_px(r) + (float)numbers_px(e, r) - (float)ex_px(r, 6) - w, y + (float)(lh - fm.line_height) / 2.0f, num, (size_t)n,
                         ex_theme_color(t, caret_line ? EX_COLOR_TEXT_MUTED : EX_COLOR_TEXT_FAINT));
        }
    }
    if (e->indent_guides) {
        char lead[64];
        size_t ls, en, nx, n, i, b[8], nb = 0, run = 0, run_start = 0;
        int w = e->fmt.indent_width > 0 ? e->fmt.indent_width : 4;
        line_range(e, line, &ls, &en, &nx);
        n = ex_buffer_read(buf(e), ls, lead, en - ls < sizeof lead ? en - ls : sizeof lead);
        for (i = 0; i < n && nb < 8; i++) {                      /* the guides stand at the start of each level the line is inside: a tab, or indent_width blanks */
            if (lead[i] == '\t') { run = 0; b[nb++] = i; }
            else if (lead[i] == ' ') { if (run == 0) run_start = i; if (++run == (size_t)w) { b[nb++] = run_start; run = 0; } }
            else break;
        }
        for (i = 0; i < nb; i++) {
            float gx = e->vx + (float)pad_e(e, r) + x_of(e, r, line, ls + b[i]) + (float)ex_px(r, 3);
            ex_fill_rect(r, gx, y, (float)ex_px(r, 1), (float)lh, ex_theme_color(t, EX_COLOR_BORDER));
        }
    }
}

static void draw_fold_marker(ExEditor *e, ExRenderer *r, const ExTheme *t, size_t line, float y, int lh, int caret_line, const WrapLine *wl, size_t seg) {
    long k = ex_folds_find_hdr(&e->folds, line);
    int folded;
    float g = (float)gutter_px(r), side = g * 0.5f, cx, cy;
    ExColor c;
    if (k < 0) return;
    folded = find_folded(e, e->folds.r[k].hs) >= 0;
    if (!folded && !caret_line) return;
    c = ex_theme_color(t, folded ? EX_COLOR_TEXT : EX_COLOR_TEXT_MUTED);
    cx = e->vx + g * 0.5f;
    cy = y + (float)lh / 2.0f;
    if (seg == 0) {
        if (folded) ex_fill_triangle(r, cx - side * 0.35f, cy - side * 0.5f, cx - side * 0.35f, cy + side * 0.5f, cx + side * 0.5f, cy, c);
        else ex_fill_triangle(r, cx - side * 0.5f, cy - side * 0.3f, cx + side * 0.5f, cy - side * 0.3f, cx, cy + side * 0.4f, c);
    }
    if (folded && seg + 1 == wl->n) {
        size_t st, en, nx;
        float x;
        ExFontMetrics fm;
        line_range(e, line, &st, &en, &nx);
        x = e->vx + (float)pad_e(e, r) + x_of(e, r, line, en) - wl->x[seg] + (float)ex_px(r, 6);
        if (ex_font_metrics(e->font, line_px(e, r), &fm) == 0)
            ex_text_draw(r, e->font, e->size, x, y + (float)(lh - fm.line_height) / 2.0f, "...", 3, ex_theme_color(t, EX_COLOR_TEXT_MUTED));
    }
}

/* What is drawn over a drawn block, besides its picture (W5): with line numbers on, the number of its last line in its last row (the first row has the first's);
 * a tint of the selection colour when a selection runs over the whole block, and of the highlight colour when a find match is inside it (its text is not on screen). */
static void block_marks(ExEditor *e, ExRenderer *r, const ExTheme *t, size_t bi, float top, int lh, ExColor sel_c) {
    const Blk *b = &e->blk[bi];
    size_t a = ex_buffer_line_start(buf(e), b->first), z = b->last + 1 < line_count(e) ? ex_buffer_line_start(buf(e), b->last + 1) - 1 : ex_buffer_size(buf(e)), k, ns = ex_doc_sel_count(e->doc);
    uint32_t rows = e->nseg && b->first < e->wn ? e->nseg[b->first] : 1;
    float h = (float)(rows ? rows : 1) * (float)lh, y0 = top > e->vy ? top : e->vy, y1 = top + h < e->vy + e->vh ? top + h : e->vy + e->vh;
    int covered = 0, matched = 0;
    if (e->line_numbers && b->last > b->first && rows > 1) draw_number(e, r, t, b->last, top + (float)(rows - 1) * (float)lh, lh, 0);
    for (k = 0; k < ns && !covered; k++) { ExSel s = ex_doc_sel(e->doc, k); if (lo(s) < hi(s) && lo(s) <= a && hi(s) > z) covered = 1; }
    for (k = 0; k < e->nhl && !matched; k++) if (e->hl[k].e > a && e->hl[k].s <= z) matched = 1;
    if (y1 <= y0 || (!covered && !matched)) return;
    {
        ExColor c = covered ? sel_c : ex_theme_color(t, EX_COLOR_HIGHLIGHT);
        c.a = c.a > 90 ? 90 : c.a;
        ex_fill_rect(r, e->vx + (float)pad_e(e, r), y0, wrap_avail(e, r), y1 - y0, c);
    }
}

void ex_editor_draw(ExEditor *e, ExRenderer *r, const ExTheme *t, int focused, int blink_on) {
    int lh, px, pad;
    if (e->scroll_pend != 0.0f) {                                          /* the glide of the wheel */
        float step = fabsf(e->scroll_pend) < 2.0f ? e->scroll_pend : e->scroll_pend * 0.3f, before = e->scroll_y;
        e->scroll_y += step;
        if (e->scroll_y < 0) e->scroll_y = 0;
        e->scroll_pend -= step;
        if (e->scroll_y == before) e->scroll_pend = 0.0f;                  /* at the top: nothing is left to do */
        if (e->scroll_pend != 0.0f) ex_ui_request_frame();
    }
    size_t nl = line_count(e), first, last, line, row, rows, caret_line, nsel = ex_doc_sel_count(e->doc), si;
    size_t cached_line = (size_t)-1;
    int bi, last_block = -1;
    WrapLine wl;
    ExFontMetrics fm;
    ExColor text = ex_theme_color(t, EX_COLOR_TEXT), sel_c = ex_theme_color(t, EX_COLOR_SELECTION);
    ExColor cur_c = ex_theme_color(t, EX_COLOR_CURSOR), comp_c = ex_theme_color(t, EX_COLOR_TEXT_MUTED);
    if (!e->font) return;
    lh = line_height_px(e, r);
    px = line_px(e, r);
    pad = pad_e(e, r);
    if (ex_font_metrics(e->font, px, &fm)) return;
    memset(&wl, 0, sizeof wl);
    ex_set_clip(r, (int)e->vx, (int)e->vy, (int)e->vw, (int)e->vh);
    geometry(e, r);
    rows = vrow_total(e);
    first = (size_t)(ts(e) > 0 ? ts(e) / (float)lh : 0);
    last = first + (size_t)(e->vh / (float)lh) + 1;
    if (last >= rows) last = rows - 1;
    caret_line = ex_buffer_line_of_offset(buf(e), ex_doc_sel(e->doc, ex_doc_primary(e->doc)).head);
    if (e->find && rows) collect_matches(e, line_of_vrow(e, first, NULL), line_of_vrow(e, last < rows ? last : rows - 1, NULL));
    else e->nhl = 0;
    for (row = first; row <= last && row < rows; row++) {
        size_t len, st, en, nx, seg, ss, se;
        int lastseg;
        char *txt;
        const ExShaped *sh;
        float y = e->vy + (float)row * (float)lh - ts(e);
        float ty = y + (float)(lh - fm.line_height) / 2.0f, segx, x0pad;
        line = line_of_vrow(e, row, &seg);
        if (e->heading_air && vrow_is_air(e, row)) continue;                    /* the blank row above a heading */
        if (line != cached_line) { wl_free(&wl); wrap_line(e, r, line, &wl); cached_line = line; }
        if (e->nblk && (bi = blk_drawn_at(e, line)) >= 0) {              /* a block drawn as the reading view draws it: once, from the top of its first row */
            if (bi != last_block) {
                float btop = y - (float)seg * (float)lh;
                last_block = bi;
                blocks_draw(e, r, t, (size_t)bi, btop, lh, focused, blink_on);
                draw_extras(e, r, t, line, btop, lh, 0, 0);
                block_marks(e, r, t, (size_t)bi, btop, lh, sel_c);              /* the number of its last line, and a tint when a selection or a match covers it (W5) */
            }
            continue;
        }
        if (seg >= wl.n) seg = wl.n - 1;
        if (e->mode != EX_EDITOR_PLAIN) { draw_layout_line(e, r, t, line, nl, y, lh, &fm, focused, blink_on, sel_c, cur_c, comp_c, &wl, seg); draw_fold_marker(e, r, t, line, y, lh, line == caret_line || (e->hover_in && e->hover_y >= y - (float)seg * (float)lh && e->hover_y < y + (float)(wl.n - seg) * (float)lh), &wl, seg); draw_extras(e, r, t, line, y, lh, line == caret_line, seg); continue; }
        txt = line_text(e, line, &len);
        if (!txt) continue;
        line_range(e, line, &st, &en, &nx);
        sh = shaped(e, r, txt, len);
        ss = wl.start[seg]; lastseg = seg + 1 == wl.n; se = lastseg ? en : wl.start[seg + 1];
        segx = wl.x[seg];
        x0pad = e->vx + (float)pad - segx;                 /* where x = 0 of the line is for this row */
        for (si = 0; si < e->nhl; si++) {                 /* find matches behind the selection */
            size_t ms = e->hl[si].s > ss ? e->hl[si].s : ss, me = e->hl[si].e < se ? e->hl[si].e : se;
            if (me <= ms || !sh) continue;
            ex_fill_rect(r, x0pad + ex_shaped_x_for_offset(sh, ms - st, len), y, ex_shaped_x_for_offset(sh, me - st, len) - ex_shaped_x_for_offset(sh, ms - st, len), (float)lh, ex_theme_color(t, EX_COLOR_HIGHLIGHT));
        }
        /* selections behind the text */
        for (si = 0; si < nsel; si++) {
            ExSel s = ex_doc_sel(e->doc, si);
            size_t a = lo(s), b = hi(s), la, lb;
            float x0, x1;
            if (a == b || b <= ss || (lastseg ? (a > en && a >= nx) : a >= se)) continue;
            la = a > ss ? a : ss;
            lb = b < se ? b : se;
            x0 = sh ? ex_shaped_x_for_offset(sh, la - st, len) : 0;
            x1 = sh ? ex_shaped_x_for_offset(sh, lb - st, len) : 0;
            if (x1 < x0) { float tmp = x0; x0 = x1; x1 = tmp; }
            if (b > en && line + 1 < nl && lastseg) x1 += (float)ex_px(r, 6); /* the selected line break */
            ex_fill_rect(r, x0pad + x0, y, x1 - x0, (float)lh, sel_c);
        }
        ex_text_draw(r, e->font, e->size, e->vx + (float)pad, ty, txt + (ss - st), se - ss, text);      /* the part of the line in this row */
        /* carets and the IME composition */
        for (si = 0; si < nsel; si++) {
            ExSel s = ex_doc_sel(e->doc, si);
            float cx;
            if (s.head < ss) continue;
            if (lastseg) { if (s.head > en || !(s.head < nx || line + 1 == nl)) continue; }
            else if (s.head >= se) continue;
            cx = x0pad + (sh ? ex_shaped_x_for_offset(sh, s.head - st, len) : 0.0f);
            if (si == ex_doc_primary(e->doc) && e->composition[0]) {
                float w = ex_text_draw(r, e->font, e->size, cx, ty, e->composition, strlen(e->composition), comp_c);
                ex_fill_rect(r, cx, y + (float)lh - (float)ex_px(r, 2), w, (float)ex_px(r, 1), comp_c);
                cx += w;
            }
            if (focused && blink_on) ex_fill_rect(r, cx, y, (float)ex_px(r, 1.5f), (float)lh, cur_c);
        }
        free(txt);
    }
    wl_free(&wl);
    ex_set_clip(r, (int)e->vx, (int)e->vy, (int)e->vw, (int)e->vh);
    if (ex_editor_placeholder_visible(e)) {                              /* an empty note says where to start */
        float ty = e->vy - ts(e) + (float)(lh - fm.line_height) / 2.0f;
        ex_text_draw(r, e->font, e->size, e->vx + (float)pad_e(e, r), ty, e->placeholder, strlen(e->placeholder), ex_theme_color(t, EX_COLOR_TEXT_FAINT));
    }
    if (e->mode != EX_EDITOR_PLAIN) {                                      /* the scroll bar */
        float bx, by, bw, bh;
        if (sb_geom(e, r, &bx, &by, &bw, &bh, NULL, NULL)) {
            ExColor c = ex_theme_color(t, EX_COLOR_TEXT_FAINT);
            c.a = e->sb_drag ? 200 : 120;
            ex_set_clip(r, (int)e->frame_x, (int)e->vy, (int)e->frame_w, (int)e->vh);
            ex_fill_round_rect(r, bx, by, bw, bh, bw / 2.0f, c);
            ex_set_clip(r, (int)e->vx, (int)e->vy, (int)e->vw, (int)e->vh);
        }
    }
    if (e->link_fn && e->link_open) {                                   /* the link suggestions under the caret */
        size_t count = e->link_n, k;
        float rowh = (float)lh, w = (float)ex_px(r, 360) * (e->size / 16.0f), h = rowh * (float)(count ? count : 1) + (float)ex_px(r, 8), cx, cy, py, pxl;
        ExColor bg = ex_theme_color(t, EX_COLOR_SURFACE), border = ex_theme_color(t, EX_COLOR_BORDER);
        ex_editor_caret_rect(e, r, &cx, &cy, NULL, NULL);
        pxl = cx;
        if (pxl + w > e->vx + e->vw) pxl = e->vx + e->vw - w;
        if (pxl < e->vx) pxl = e->vx;
        py = cy + (float)lh + 2.0f;
        if (py + h > e->vy + e->vh && cy - h - 2.0f >= e->vy) py = cy - h - 2.0f;
        e->sp_x = pxl; e->sp_y = py + (float)ex_px(r, 4); e->sp_w = w; e->sp_rowh = rowh;
        ex_fill_round_rect(r, pxl, py, w, h, (float)ex_px(r, 6), border);
        ex_fill_round_rect(r, pxl + 1, py + 1, w - 2, h - 2, (float)ex_px(r, 5), bg);
        if (!count) ex_text_draw(r, e->font, e->size, pxl + (float)ex_px(r, 8), py + (float)ex_px(r, 4) + (rowh - (float)fm.line_height) / 2.0f, "No matching notes", 17, ex_theme_color(t, EX_COLOR_TEXT_FAINT));
        for (k = 0; k < count; k++) {
            char lab[400], det[200];
            float ry = py + (float)ex_px(r, 4) + rowh * (float)k, inner = w - 2.0f * (float)ex_px(r, 8), dw, lw;
            ex_text_fit(r, e->font, e->size * 0.85f, e->link_items[k].detail, strlen(e->link_items[k].detail), inner * 0.4f, det, sizeof det);     /* the detail takes at most 40% of the row */
            dw = det[0] ? ex_text_measure(r, e->font, e->size * 0.85f, det, strlen(det)) : 0;
            lw = inner - (dw > 0 ? dw + (float)ex_px(r, 8) : 0);
            ex_text_fit(r, e->font, e->size, e->link_items[k].label, strlen(e->link_items[k].label), lw, lab, sizeof lab);                      /* a long name ends in "..." inside the popup */
            if (k == e->link_sel) ex_fill_rect(r, pxl + 2, ry, w - 4, rowh, ex_theme_color(t, EX_COLOR_SELECTION));
            ex_text_draw(r, e->font, e->size, pxl + (float)ex_px(r, 8), ry + (rowh - (float)fm.line_height) / 2.0f, lab, strlen(lab), ex_theme_color(t, EX_COLOR_TEXT));
            if (dw > 0) ex_text_draw(r, e->font, e->size * 0.85f, pxl + w - dw - (float)ex_px(r, 8), ry + (rowh - (float)fm.line_height * 0.85f) / 2.0f, det, strlen(det), ex_theme_color(t, EX_COLOR_TEXT_MUTED));
        }
    }
    if (e->slash && e->slash_open) {                                    /* the slash menu under the caret */
        size_t count = ex_slash_count(e->slash), rows = count ? (count < 8 ? count : 8) : 1, sel = ex_slash_selected(e->slash), first = 0, k;
        float rowh = (float)lh, w = (float)ex_px(r, 300) * (e->size / 16.0f), h = rowh * (float)rows + (float)ex_px(r, 8), cx, cy, py, pxl;
        ExColor bg = ex_theme_color(t, EX_COLOR_SURFACE), border = ex_theme_color(t, EX_COLOR_BORDER);
        ex_editor_caret_rect(e, r, &cx, &cy, NULL, NULL);
        pxl = cx;
        if (pxl + w > e->vx + e->vw) pxl = e->vx + e->vw - w;
        if (pxl < e->vx) pxl = e->vx;
        py = cy + (float)lh + 2.0f;
        if (py + h > e->vy + e->vh && cy - h - 2.0f >= e->vy) py = cy - h - 2.0f;
        if (sel >= rows) first = sel - rows + 1;
        e->sp_x = pxl; e->sp_y = py + (float)ex_px(r, 4); e->sp_w = w; e->sp_rowh = rowh; e->sp_first = first; e->sp_rows = count ? rows : 0;
        ex_fill_round_rect(r, pxl, py, w, h, (float)ex_px(r, 6), border);
        ex_fill_round_rect(r, pxl + 1, py + 1, w - 2, h - 2, (float)ex_px(r, 5), bg);
        if (!count) ex_text_draw(r, e->font, e->size, pxl + (float)ex_px(r, 8), py + (float)ex_px(r, 4) + (rowh - (float)fm.line_height) / 2.0f, "No matching commands", 20, ex_theme_color(t, EX_COLOR_TEXT_FAINT));
        for (k = 0; k < rows && first + k < count; k++) {
            const ExSlashItem *it = ex_slash_item(e->slash, first + k);
            float ry = py + (float)ex_px(r, 4) + rowh * (float)k;
            if (first + k == sel) ex_fill_rect(r, pxl + 2, ry, w - 4, rowh, ex_theme_color(t, EX_COLOR_SELECTION));
            ex_text_draw(r, e->font, e->size, pxl + (float)ex_px(r, 8), ry + (rowh - (float)fm.line_height) / 2.0f, it->name, strlen(it->name), ex_theme_color(t, it->available ? EX_COLOR_TEXT : EX_COLOR_TEXT_FAINT));
        }
    }
    pe_overlay(e, r, t, blink_on);                                      /* the edit box and the calendar of a property (W6b, W6d) */
    ex_set_clip(r, 0, 0, -1, -1);
}
