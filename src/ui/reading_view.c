/* The reading view: a note drawn as text laid out to the width of its pane. The reading model
 * (exhaust_reading.h) gives the blocks; this module wraps their text, draws it with the theme and
 * follows links and callout folds. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "reading_view.h"
#include "exhaust_diagram.h"
#include "exhaust_find.h"
#include "exhaust_diagramdraw.h"
#include "exhaust_math.h"

typedef enum OpKind { OP_TEXT, OP_RECT, OP_BOX, OP_CHEVRON, OP_RULE, OP_IMAGE, OP_CARD, OP_MATH, OP_DIAGRAM, OP_HOT } OpKind;   /* HOT: a place a click follows, drawn as nothing (a node of a diagram that is a link) */

typedef struct Op {
    OpKind kind;
    float x, y, w, h;
    const char *text; size_t len;
    ExFont *font; float size;
    int fg, bg;               /* color tokens, -1 none */
    int alpha;                /* RECT: 0 means opaque */
    unsigned flags;           /* EX_RS_* for underline and strike */
    int link;                 /* index into links, or -1 */
    int toggle;               /* callout id for a title, or -1 */
    int checked;              /* BOX */
    int open;                 /* CHEVRON */
    const char *path;         /* IMAGE and CARD: the file's path in the vault (owned by the view) */
    int media;                /* CARD: 2 audio, 3 video, 4 PDF, 5 canvas, 6 an address that is not loaded */
    int svg_w;                /* IMAGE: the width an SVG is drawn at */
    const ExDiagram *diag;    /* DIAGRAM: the layout (owned by the view's cache until the next layout); size is the font size of one em */
    const ExMath *math;       /* MATH: the layout (owned by the view's cache until the next layout); size is the font size, base_y the baseline below the top */
    float base_y;
} Op;

typedef struct Link { ExRSpanKind kind; const char *target; } Link;

struct ExReadingView {
    ExReading *model;
    char *plain;
    float vx, vy, vw, vh, scroll;
    float scroll_pend;                 /* pixels of a wheel turn still to scroll */
    float *htop; size_t nhtop;         /* the top of each block that is a heading, from the last layout (-1: not laid out), for a link to a heading of the page */
    char *want_heading;                /* a heading to scroll to after the next layout (a link to it was followed; ISSUES 119 i) */
    float want_scroll;                 /* a scroll position to go to once the page has been laid out and has room to scroll (a restored session; 0: none) */
    int sb_drag; float sb_grab;        /* the scroll bar thumb is being dragged */
    float col_x, col_w;          /* where a header widget goes so that its text lines up with the page's (set by layout) */
    float head;                  /* height of a header widget (the inline title) above the first block: it scrolls with the page */
    float laid_w, laid_scale, content_h;
    float laid_base;                   /* the text size and the font generation the page was laid out for: a change of either (W7) lays it out again */
    unsigned long laid_fgen;
    int dirty;
    Op *ops; size_t nops, capops;      /* backgrounds first (in `back`), then foreground */
    Op *back; size_t nback, capback;
    Link *links; size_t nlinks, caplinks;
    unsigned char *closed;             /* per callout id: 1 = folded shut */
    size_t nclosed;
    unsigned char *cdef;               /* per callout id: what its marker says (1 = shut), to tell a toggle from the default (W9) */
    unsigned long long *ckey;          /* per callout id: its key (see CalloutOvr) */
    struct CalloutOvr { unsigned long long key; int closed; } *covr;   /* what the reader toggled, by key; newest last, at most OVR_MAX (W9) */
    size_t ncovr;
    /* find in the page (W9): the text as drawn, the matches in it and the current one; made only while a find is open */
    ExFind *find;                      /* the compiled pattern; the find bar's, not owned */
    char *ftext; size_t flen;
    size_t *fstart; size_t nfstart;    /* for each op: where its text starts in ftext, or NOPOS */
    size_t *fidx; size_t nfidx;        /* the ops that have text, in order (their starts grow) */
    size_t (*fm)[2]; size_t nfm, capfm;   /* the matches [start, end) in ftext, at most FIND_MAX */
    long fcur; size_t fcur_start;      /* the current match, or -1; where it started, to keep it when the page is laid out again */
    int fdirty, fwant, ferr;           /* the pattern changed; go to the first match at or below the top; the pattern took too long */
    unsigned long fgen;                /* grows whenever the matches or the current one change */
    char **owned; size_t nowned, capowned;   /* texts made while laying out (placeholders), freed with the layout */
    ExReadingLinkFn on_link; void *link_user;
    int press_link, press_toggle;
    float base_size;
    char *src; size_t src_len;         /* the text last given, kept to build the page again when the line-break setting changes */
    float foot_em;                     /* room left under a table, in em, for the editor's Add row strip (ex_readingview_set_table_foot) */
    int inline_mode;                   /* drawn inside an editor, in the room of one block: no margin, no column, its height is its content (ex_readingview_set_inline) */
    int strict, unlimited;             /* strict_line_breaks; readable_line_length off (the page is as wide as the pane) */
    int props;                         /* properties_in_document: 0 visible, 1 hidden (until the application says), 2 source */
    float page_scale;                  /* 1, or the factor of the slides' larger text: the page gets wider with it */
    int vcenter; float laid_vh;        /* a page shorter than the window stands in its middle (the slides, ISSUES 71); laid_vh: the window's height it was laid out for */
    ExReadingMedia media;
    unsigned long img_version;
    ExMathCache *math;                 /* layouts of equations, kept between layouts (6d-i) */
    ExDiagramCache *dgc;               /* layouts of Mermaid diagrams (6d-ii), the same way */
    int dg_budget, dg_pending;         /* at most 3 new diagrams a pass */
    int math_budget, math_pending;     /* equations made in this layout, at most 24 a pass: the rest stay source until the next frame */
    struct TCell { float x, y, w, h; int row, col; } *tcells; size_t ntcells, captc;   /* the cells of the tables of the last layout, in content coordinates (W5) */
};

/* ---- storage helpers ---- */

static void push_op(Op **a, size_t *n, size_t *cap, const Op *o) {
    if (*n == *cap) {
        size_t nc = *cap ? *cap * 2 : 256;
        Op *na = realloc(*a, nc * sizeof **a);
        if (!na) return;
        *a = na; *cap = nc;
    }
    (*a)[(*n)++] = *o;
}

static int add_link(ExReadingView *v, ExRSpanKind kind, const char *target) {
    if (v->nlinks == v->caplinks) {
        size_t nc = v->caplinks ? v->caplinks * 2 : 32;
        Link *nl = realloc(v->links, nc * sizeof *nl);
        if (!nl) return -1;
        v->links = nl; v->caplinks = nc;
    }
    v->links[v->nlinks].kind = kind;
    v->links[v->nlinks].target = target;
    return (int)v->nlinks++;
}

#define OVR_MAX 256
#define FIND_MAX 10000
#define NOPOS ((size_t)-1)

static unsigned long long fnv_byte(unsigned long long h, unsigned char c) { h ^= c; h *= 1099511628211ull; return h; }

/* The state of every callout: what its marker says, then what the reader toggled (W9). A callout's key tells it from the others whatever their number
 * (docs/formats.md, View state that stays): FNV-1a over its type, its title as drawn and how many callouts before it have the same two. */
static void reset_closed(ExReadingView *v) {
    size_t i, max_id = 0, nb = ex_reading_block_count(v->model);
    unsigned long long *base;
    int f;
    for (i = 0; i < nb; i++) {
        const ExRBlock *b = ex_reading_block(v->model, i);
        for (f = 0; f < b->nframes; f++) if (b->frame_callout[f] >= 0 && (size_t)b->frame_id[f] + 1 > max_id) max_id = (size_t)b->frame_id[f] + 1;
    }
    free(v->closed); free(v->cdef); free(v->ckey);
    v->closed = calloc(max_id ? max_id : 1, 1);
    v->cdef = calloc(max_id ? max_id : 1, 1);
    v->ckey = calloc(max_id ? max_id : 1, sizeof *v->ckey);
    base = calloc(max_id ? max_id : 1, sizeof *base);
    v->nclosed = max_id;
    if (!v->closed || !v->cdef || !v->ckey || !base) { free(base); free(v->closed); free(v->cdef); free(v->ckey); v->closed = v->cdef = NULL; v->ckey = NULL; v->nclosed = 0; return; }
    for (i = 0; i < nb; i++) {
        const ExRBlock *b = ex_reading_block(v->model, i);
        for (f = 0; f < b->nframes; f++) if (b->frame_callout[f] >= 0 && b->frame_fold[f] == 2) v->cdef[b->frame_id[f]] = 1;
        if (b->kind == EX_RBK_CALLOUT_TITLE && b->nframes > 0 && b->frame_callout[b->nframes - 1] >= 0) {         /* the callout's own title block names it */
            int id = b->frame_id[b->nframes - 1];
            unsigned long long h = 14695981039346656037ull;
            size_t k;
            h = fnv_byte(h, (unsigned char)b->frame_callout[b->nframes - 1]);
            h = fnv_byte(h, 0x1f);
            for (k = 0; k < b->nspans; k++) { const char *t = b->spans[k].text; if (t) for (; *t; t++) h = fnv_byte(h, (unsigned char)*t); }
            h = fnv_byte(h, 0x1f);
            if (id >= 0 && (size_t)id < max_id) base[id] = h;
        }
    }
    for (i = 0; i < max_id; i++) {                                           /* the number of earlier callouts with the same type and title, mixed in */
        unsigned long long h = base[i];
        size_t before = 0, k;
        char digits[24];
        if (!h) continue;
        for (k = 0; k < i; k++) if (base[k] == h) before++;
        snprintf(digits, sizeof digits, "%zu", before);
        for (k = 0; digits[k]; k++) h = fnv_byte(h, (unsigned char)digits[k]);
        v->ckey[i] = h;
    }
    free(base);
    for (i = 0; i < max_id; i++) {
        size_t k;
        v->closed[i] = v->cdef[i];
        if (!v->ckey[i]) continue;
        for (k = 0; k < v->ncovr; k++) if (v->covr[k].key == v->ckey[i]) { v->closed[i] = (unsigned char)(v->covr[k].closed != 0); break; }
    }
}

/* The reader toggled callout `id`: remember it by key, or forget it when it is back to what the marker says. */
static void remember_toggle(ExReadingView *v, size_t id) {
    size_t k;
    unsigned long long key;
    if (id >= v->nclosed || !v->ckey || !v->ckey[id]) return;
    key = v->ckey[id];
    for (k = 0; k < v->ncovr; k++) if (v->covr[k].key == key) break;
    if (k < v->ncovr) { memmove(v->covr + k, v->covr + k + 1, (v->ncovr - k - 1) * sizeof *v->covr); v->ncovr--; }      /* (it moves to the end, as the newest) */
    if (v->closed[id] == v->cdef[id]) return;
    if (v->ncovr == OVR_MAX) { memmove(v->covr, v->covr + 1, (OVR_MAX - 1) * sizeof *v->covr); v->ncovr--; }
    if (!v->covr) v->covr = malloc(OVR_MAX * sizeof *v->covr);
    if (!v->covr) { v->ncovr = 0; return; }
    v->covr[v->ncovr].key = key; v->covr[v->ncovr].closed = v->closed[id];
    v->ncovr++;
}

char *ex_readingview_callout_state(const ExReadingView *v) {
    size_t i;
    char *out = malloc(v->ncovr * 18 + 1), *w = out;
    if (!out) return NULL;
    for (i = 0; i < v->ncovr; i++) w += sprintf(w, "%s%c%016llx", i ? " " : "", v->covr[i].closed ? 'c' : 'o', v->covr[i].key);
    *w = 0;
    return out;
}

void ex_readingview_set_callout_state(ExReadingView *v, const char *state) {
    const char *p = state ? state : "";
    size_t n = 0;
    free(v->covr); v->covr = NULL; v->ncovr = 0;
    v->covr = malloc(OVR_MAX * sizeof *v->covr);
    while (v->covr && *p) {
        int ok = 1, k;
        unsigned long long key = 0;
        while (*p == ' ' || *p == '\t') p++;
        if (!*p) break;
        if ((p[0] != 'c' && p[0] != 'o')) ok = 0;
        for (k = 1; ok && k <= 16; k++) {
            char c = p[k];
            int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
            if (d < 0) ok = 0; else key = key * 16 + (unsigned long long)d;
        }
        if (ok && p[17] != 0 && p[17] != ' ' && p[17] != '\t') ok = 0;
        if (ok && n < OVR_MAX) { v->covr[n].key = key; v->covr[n].closed = p[0] == 'c'; n++; }
        while (*p && *p != ' ' && *p != '\t') p++;                          /* a word that is not a state is skipped */
    }
    v->ncovr = n;
    if (v->model) { reset_closed(v); v->dirty = 1; }
}

ExReadingView *ex_readingview_create(const char *text, size_t len) {
    ExReadingView *v = calloc(1, sizeof *v);
    if (!v) return NULL;
    v->press_link = v->press_toggle = -1;
    v->fcur = -1; v->fcur_start = NOPOS;                    /* (find: no current match) */
    v->props = 1;                                           /* hidden, as the page has always been: only a note's own tab is told otherwise */
    v->base_size = 16.0f;
    v->math = ex_mathcache_create();
    v->dgc = ex_diagcache_create();
    ex_readingview_set_text(v, text, len);
    return v;
}

void ex_readingview_set_text(ExReadingView *v, const char *text, size_t len) {
    ex_reading_free(v->model);
    free(v->plain);
    if (text != v->src) {                                   /* (a rebuild passes the kept text itself) */
        char *copy = malloc(len + 1);
        if (copy) { memcpy(copy, text, len); copy[len] = 0; }
        free(v->src); v->src = copy; v->src_len = copy ? len : 0;
        if (copy) text = copy;
    }
    v->model = ex_reading_build_props(text, len, v->strict, v->props);
    v->plain = v->model ? ex_reading_plain_text(v->model) : NULL;
    v->dirty = 1;
    if (v->model) reset_closed(v);
}

void ex_readingview_free(ExReadingView *v) {
    if (!v) return;
    ex_reading_free(v->model);
    { size_t i; for (i = 0; i < v->nowned; i++) free(v->owned[i]); free(v->owned); }
    free(v->src); free(v->plain); free(v->ops); free(v->back); free(v->links); free(v->closed); free(v->cdef); free(v->ckey); free(v->covr); free(v->tcells);
    free(v->ftext); free(v->fstart); free(v->fidx); free(v->fm); free(v->htop); free(v->want_heading);
    ex_mathcache_free(v->math);
    ex_diagcache_free(v->dgc);
    free(v);
}

void ex_readingview_set_link_handler(ExReadingView *v, ExReadingLinkFn fn, void *user) { v->on_link = fn; v->link_user = user; }
void ex_readingview_set_viewport(ExReadingView *v, float x, float y, float w, float h) { v->vx = x; v->vy = y; v->vw = w; v->vh = h; }
float ex_readingview_scroll_y(const ExReadingView *v) { return v->scroll; }
float ex_readingview_content_height(const ExReadingView *v) { return v->content_h; }
int ex_readingview_math_pending(const ExReadingView *v) { return v ? v->math_pending : 0; }
int ex_readingview_diagram_pending(const ExReadingView *v) { return v ? v->dg_pending : 0; }
size_t ex_readingview_cell_count(const ExReadingView *v) { return v ? v->ntcells : 0; }
int ex_readingview_cell(const ExReadingView *v, size_t i, int *row, int *col, float *x, float *y, float *w, float *h) {
    if (!v || i >= v->ntcells) return 0;
    if (row) *row = v->tcells[i].row;
    if (col) *col = v->tcells[i].col;
    if (x) *x = v->tcells[i].x;
    if (y) *y = v->tcells[i].y;
    if (w) *w = v->tcells[i].w;
    if (h) *h = v->tcells[i].h;
    return 1;
}
char *ex_readingview_plain_text(const ExReadingView *v) { char *p = malloc((v->plain ? strlen(v->plain) : 0) + 1); if (p) strcpy(p, v->plain ? v->plain : ""); return p; }

static void clamp_scroll(ExReadingView *v) {
    float max = v->content_h > v->vh ? v->content_h - v->vh : 0;
    if (v->scroll > max) v->scroll = max;
    if (v->scroll < 0) v->scroll = 0;
}
void ex_readingview_column(const ExReadingView *v, float *x, float *w) { *x = v->col_x; *w = v->col_w; }
void ex_readingview_set_head(ExReadingView *v, float px) { if (px < 0) px = 0; if (px != v->head) { v->head = px; v->dirty = 1; } }
/* The setting properties_in_document: a change builds the page again from the text it was given. */
void ex_readingview_set_properties(ExReadingView *v, int mode) {
    if (!v) return;
    if (mode < 0 || mode > 2) mode = 1;
    if (mode == v->props) return;
    v->props = mode;
    if (v->src) ex_readingview_set_text(v, v->src, v->src_len);
}
/* The settings strict_line_breaks and readable_line_length. A change builds the page again from the text it was given. */
void ex_readingview_set_options(ExReadingView *v, int strict_line_breaks, int readable_line_length) {
    int unlimited = !readable_line_length;
    if (!v) return;
    if (unlimited != v->unlimited) { v->unlimited = unlimited; v->dirty = 1; }
    if (strict_line_breaks != v->strict) {
        v->strict = strict_line_breaks;
        if (v->src) ex_readingview_set_text(v, v->src, v->src_len);
        else v->dirty = 1;
    }
}
/* A view that is one block of an editor's live preview (a table, an equation, a diagram, a picture): no margin and no column, as wide as the room it is given. */
static void layout(ExReadingView *v, ExRenderer *r, float avail_w);
void ex_readingview_set_table_foot(ExReadingView *v, float em) { if (v && v->foot_em != em) { v->foot_em = em; v->dirty = 1; } }
void ex_readingview_set_inline(ExReadingView *v) { if (v && !v->inline_mode) { v->inline_mode = 1; v->dirty = 1; } }
/* Lays the page out for a width (if that is not done) and returns its height; the equations and diagrams it still has to make (a layout makes a few each time) can change it. */
float ex_readingview_measure(ExReadingView *v, ExRenderer *r, float width, float base_size) {
    if (!v || !v->model || width <= 0) return 0;
    v->vw = width;
    v->base_size = base_size > 0 ? base_size : 16.0f;
    if (v->media.images && ex_imagecache_version(v->media.images) != v->img_version) { v->img_version = ex_imagecache_version(v->media.images); v->dirty = 1; }
    if (v->dirty || fabsf(v->laid_w - v->vw) > 0.5f || v->laid_scale != ex_renderer_scale(r) || v->laid_base != v->base_size || v->laid_fgen != ex_fontlib_generation(ex_renderer_fonts(r)) || (v->vcenter && fabsf(v->laid_vh - v->vh) > 0.5f)) layout(v, r, v->vw);
    return v->content_h;
}
void ex_readingview_set_vcenter(ExReadingView *v, int on) { if (v && v->vcenter != (on != 0)) { v->vcenter = on != 0; v->dirty = 1; } }
void ex_readingview_set_page_scale(ExReadingView *v, float f) { if (v && f > 0 && f != v->page_scale) { v->page_scale = f; v->dirty = 1; } }
void ex_readingview_scroll(ExReadingView *v, float dy) { v->scroll += dy; clamp_scroll(v); }
void ex_readingview_scroll_smooth(ExReadingView *v, float dy) { v->scroll_pend += dy; ex_ui_request_frame(); }
void ex_readingview_set_scroll(ExReadingView *v, float y) { v->scroll = y; clamp_scroll(v); }
/* A heading block's text is `name`: its spans joined, blind to ASCII case (a link is written as the heading reads). */
static int heading_is(const ExRBlock *b, const char *name) {
    size_t k, at = 0, n = strlen(name);
    for (k = 0; k < b->nspans; k++) {
        const char *t = b->spans[k].text ? b->spans[k].text : "";
        size_t j;
        for (j = 0; t[j]; j++, at++) {
            char x = t[j], y;
            if (at >= n) return 0;
            y = name[at];
            if (x >= 'A' && x <= 'Z') x = (char)(x + 32);
            if (y >= 'A' && y <= 'Z') y = (char)(y + 32);
            if (x != y) return 0;
        }
    }
    return at == n;
}
void ex_readingview_scroll_to_heading(ExReadingView *v, const char *name) {
    size_t n;
    if (!v || !name) return;
    n = strlen(name);
    free(v->want_heading);
    v->want_heading = malloc(n + 1);
    if (v->want_heading) memcpy(v->want_heading, name, n + 1);
    v->dirty = 1;
}
void ex_readingview_restore_scroll(ExReadingView *v, float y) { if (v) { v->want_scroll = y > 0 && y == y ? y : 0; v->dirty = 1; } }

void ex_readingview_key(ExReadingView *v, ExKey key) {
    float page = v->vh * 0.9f, line = 40.0f;
    switch (key) {
    case EX_KEY_DOWN: v->scroll += line; break;
    case EX_KEY_UP: v->scroll -= line; break;
    case EX_KEY_PAGE_DOWN: case EX_KEY_SPACE: v->scroll += page; break;
    case EX_KEY_PAGE_UP: v->scroll -= page; break;
    case EX_KEY_HOME: v->scroll = 0; break;
    case EX_KEY_END: v->scroll = v->content_h; break;
    default: return;
    }
    clamp_scroll(v);
}

/* ---- layout ---- */

typedef struct Lay {
    ExReadingView *v;
    ExRenderer *r;
    float base, lh_mul;
    float x_left, x_right;     /* the line's edges for the current block */
    float x, y;                /* the cursor */
    float line_h;
    int line_started;
} Lay;

/* An equation's layout from the cache, making at most 24 new ones in a pass (the rest of a note full of equations shows as source and is made in the
 * next frames: the cost of a frame does not grow with the number of equations). */
static const ExMath *math_for(ExReadingView *v, ExFont *mf, const char *s, size_t n, int display) {
    const ExMath *m;
    if (!v->math || !mf) return NULL;
    m = ex_mathcache_lookup(v->math, mf, s, n, display);
    if (m) return m;
    if (v->math_budget <= 0) { v->math_pending = 1; return NULL; }
    v->math_budget--;
    return ex_mathcache_get(v->math, mf, s, n, display);
}

/* A diagram's layout from the cache, at most 3 new ones in a pass. */
static const ExDiagram *diagram_for(ExReadingView *v, ExFont *f, const char *s, size_t n) {
    const ExDiagram *d;
    if (!v->dgc || !f) return NULL;
    d = ex_diagcache_lookup(v->dgc, f, s, n);
    if (d) return d;
    if (v->dg_budget <= 0) { v->dg_pending = 1; return NULL; }
    v->dg_budget--;
    return ex_diagcache_get(v->dgc, f, s, n);
}

static int strcasecmp_ascii(const char *a, const char *b) {
    for (; *a && *b; a++, b++) { char x = *a, y = *b; if (x >= 'A' && x <= 'Z') x = (char)(x + 32); if (y >= 'A' && y <= 'Z') y = (char)(y + 32); if (x != y) return 1; }
    return *a || *b;
}

static ExFont *font_for(Lay *L, unsigned st) {
    int mono = (st & EX_RS_CODE) != 0, bold = (st & EX_RS_BOLD) != 0, italic = (st & EX_RS_ITALIC) != 0;
    return ex_font_role(ex_renderer_fonts(L->r), mono ? EX_FONT_ROLE_MONO : EX_FONT_ROLE_TEXT, bold, italic);     /* W7: the families come from the settings and the theme */
}

static float line_height(Lay *L, float size) {
    ExFontMetrics m;
    ExFont *f = font_for(L, 0);
    if (ex_text_metrics(L->r, f, size, &m) != 0) return size * 1.5f * ex_renderer_scale(L->r);
    return (float)m.line_height * L->lh_mul;
}

/* Lays out spans between x_left and x_right starting at the cursor; leaves the cursor at the start of the line after the last one. */
static void flow(Lay *L, const ExRSpan *sp, size_t n, unsigned base_style, float size_mul, int base_fg) {
    size_t i;
    float size = L->base * size_mul, lh = line_height(L, size);
    L->line_h = lh;
    L->x = L->x_left;
    for (i = 0; i < n; i++) {
        const ExRSpan *s = &sp[i];
        unsigned st = s->style | base_style;
        int fg = base_fg, bg = -1, link = -1;
        float sz = size;
        const char *t = s->text ? s->text : "";
        char buf[256];
        size_t pos = 0, tl = strlen(t);
        float yoff = 0;
        if (s->kind == EX_RSK_BREAK) {
            if (t[0] == '\n' || !t[0]) { L->y += lh; L->x = L->x_left; }   /* a hard break, and a single line break with strict_line_breaks off (the model makes it a blank when on) */
            continue;
        }
        if (s->kind == EX_RSK_LINK_EXTERNAL || s->kind == EX_RSK_LINK_INTERNAL) { fg = EX_COLOR_LINK; st |= EX_RS_UNDERLINE; link = add_link(L->v, s->kind, s->target); }
        else if (s->kind == EX_RSK_TAG) { fg = EX_COLOR_TAG; link = add_link(L->v, s->kind, s->target); }
        else if (s->kind == EX_RSK_FOOTNOTE_REF) { fg = EX_COLOR_LINK; sz = size * 0.75f; yoff = -size * 0.3f * ex_renderer_scale(L->r); link = add_link(L->v, s->kind, s->target); }
        else if (s->kind == EX_RSK_IMAGE) { snprintf(buf, sizeof buf, "[image: %s]", t); t = buf; tl = strlen(buf); fg = EX_COLOR_TEXT_MUTED; bg = EX_COLOR_CODE_BACKGROUND; }
        else if (s->kind == EX_RSK_EMBED) { snprintf(buf, sizeof buf, "[embedded: %s]", t); t = buf; tl = strlen(buf); fg = EX_COLOR_TEXT_MUTED; bg = EX_COLOR_CODE_BACKGROUND; }
        else if (s->kind == EX_RSK_MATH) {
            ExFont *mf = L->v->math ? ex_font_builtin(ex_renderer_fonts(L->r), EX_FONT_MATH) : NULL;
            const ExMath *m = mf ? math_for(L->v, mf, t, tl, 0) : NULL;
            if (m && !ex_math_error(m)) {   /* an equation in the line: one object, wrapped as a word, on the text's baseline */
                float mscale = ex_renderer_scale(L->r), mw = ex_math_width(m) * sz * mscale;
                ExFontMetrics fm;
                Op op;
                if (L->x + mw > L->x_right && L->x > L->x_left) { L->y += lh; L->x = L->x_left; }
                memset(&op, 0, sizeof op);
                op.kind = OP_MATH; op.x = L->x; op.y = L->y; op.w = mw; op.h = lh; op.math = m; op.size = sz; op.fg = EX_COLOR_TEXT; op.bg = -1; op.link = -1; op.toggle = -1;
                op.font = font_for(L, 0);
                op.base_y = ex_text_metrics(L->r, op.font, sz, &fm) == 0 ? (lh - (float)fm.line_height) / 2.0f + (float)fm.ascent : lh * 0.75f;
                push_op(&L->v->ops, &L->v->nops, &L->v->capops, &op);
                L->x += mw;
                continue;
            }
            fg = m ? EX_COLOR_ERROR : EX_COLOR_CODE_TEXT; bg = EX_COLOR_CODE_BACKGROUND; st |= EX_RS_CODE;   /* what cannot be laid out stays as its source */
        }
        if (st & EX_RS_CODE && s->kind == EX_RSK_TEXT) { fg = EX_COLOR_CODE_TEXT; bg = EX_COLOR_CODE_BACKGROUND; }
        if (st & EX_RS_SUB) { sz = size * 0.75f; yoff = size * 0.2f * ex_renderer_scale(L->r); }
        if (st & EX_RS_SUP && s->kind != EX_RSK_FOOTNOTE_REF) { sz = size * 0.75f; yoff = -size * 0.3f * ex_renderer_scale(L->r); }
        if (st & EX_RS_HIGHLIGHT) bg = EX_COLOR_HIGHLIGHT;
        /* a wikilink without its own label shows "Page > Heading" */
        if (s->kind == EX_RSK_LINK_INTERNAL && s->target && strcmp(t, s->target) == 0) {
            char *o = malloc(tl * 2 + 8), *w;
            size_t k;
            if (o) {
                w = o;
                for (k = 0; k < tl; k++) {
                    if (t[k] == '#' && t[k + 1] == '^') { memcpy(w, " > ", 3); w += 3; k++; }
                    else if (t[k] == '#') { memcpy(w, " > ", 3); w += 3; }
                    else *w++ = t[k];
                }
                *w = 0;
                snprintf(buf, sizeof buf, "%s", o);
                free(o);
                t = buf; tl = strlen(buf);
            }
        }
        {
            ExFont *font = font_for(L, st);
            while (pos < tl) {
                size_t e = pos, tok_end;
                float w;
                Op op;
                while (e < tl && t[e] != ' ' && t[e] != '\n') e++;                     /* a word */
                tok_end = e;
                while (tok_end < tl && (t[tok_end] == ' ' || t[tok_end] == '\n')) tok_end++;       /* and the spaces after it */
                if (tok_end == pos) tok_end = pos + 1;
                w = ex_text_measure(L->r, font, sz, t + pos, tok_end - pos);
                {
                    float vis = ex_text_measure(L->r, font, sz, t + pos, e - pos);
                    if (L->x + vis > L->x_right && L->x > L->x_left) { L->y += lh; L->x = L->x_left; }
                }
                memset(&op, 0, sizeof op);
                op.kind = OP_TEXT; op.x = L->x; op.y = L->y + yoff; op.w = w; op.h = lh;
                op.text = s->text ? t + pos : t + pos; op.len = tok_end - pos;
                op.font = font; op.size = sz; op.fg = fg; op.bg = bg; op.flags = st; op.link = link; op.toggle = -1;
                if (t == buf) {                                  /* a placeholder text lives in a local buffer: keep a copy that lasts as long as the layout */
                    char *copy = malloc(op.len + 1);
                    if (copy) {
                        memcpy(copy, t + pos, op.len); copy[op.len] = 0; op.text = copy;
                        if (L->v->nowned == L->v->capowned) { size_t nc = L->v->capowned ? L->v->capowned * 2 : 16; char **no = realloc(L->v->owned, nc * sizeof *no); if (no) { L->v->owned = no; L->v->capowned = nc; } }
                        if (L->v->nowned < L->v->capowned) L->v->owned[L->v->nowned++] = copy; else free(copy);
                    }
                }
                push_op(&L->v->ops, &L->v->nops, &L->v->capops, &op);
                L->x += w;
                pos = tok_end;
            }
        }
    }
    L->y += lh;
    L->x = L->x_left;
}


/* ---- embedded media (6c-v) ---- */

void ex_readingview_set_media(ExReadingView *v, const ExReadingMedia *m) { if (v) { if (m) v->media = *m; else memset(&v->media, 0, sizeof v->media); v->dirty = 1; } }

static char *own(ExReadingView *v, const char *s) {
    size_t n = strlen(s);
    char *c = malloc(n + 1);
    if (!c) return NULL;
    memcpy(c, s, n + 1);
    if (v->nowned == v->capowned) { size_t nc = v->capowned ? v->capowned * 2 : 16; char **no = realloc(v->owned, nc * sizeof *no); if (!no) { free(c); return NULL; } v->owned = no; v->capowned = nc; }
    v->owned[v->nowned++] = c;
    return c;
}

/* The media a paragraph is only made of, or 0. Lays it out at the cursor and advances it. */
static int layout_media(Lay *L, const ExRBlock *b, float x0, float col_w, float em) {
    ExReadingView *v = L->v;
    const ExRSpan *s = NULL;
    size_t i;
    char name[400], size[40], frag[200], path[700];
    int kind;
    Op op;
    for (i = 0; i < b->nspans; i++) {
        if (b->spans[i].kind == EX_RSK_BREAK) continue;
        if (s) return 0;
        s = &b->spans[i];
    }
    if (!s || (s->kind != EX_RSK_EMBED && s->kind != EX_RSK_IMAGE) || !s->target || b->marker) return 0;
    ex_embed_split(s->kind == EX_RSK_IMAGE && s->text && s->text[0] && strchr(s->text, '|') ? s->text : s->target, name, sizeof name, size, sizeof size, frag, sizeof frag);
    if (s->kind == EX_RSK_IMAGE) {                                         /* a Markdown image: the address is the target, a size may follow a | in the alt text */
        const char *bar = s->text ? strrchr(s->text, '|') : NULL;
        ex_embed_split(s->target, name, sizeof name, NULL, 0, frag, sizeof frag);
        size[0] = 0;
        if (bar) snprintf(size, sizeof size, "%s", bar + 1);
    }
    memset(&op, 0, sizeof op);
    op.link = -1; op.toggle = -1; op.fg = EX_COLOR_TEXT; op.bg = -1;
    if (!strncmp(name, "http://", 7) || !strncmp(name, "https://", 8)) {   /* an address: external images need the network and are off by default */
        float lh = line_height(L, L->base), h = lh * 2.6f;
        char label[500];
        snprintf(label, sizeof label, "External image, not loaded: %s", name);
        op.kind = OP_CARD; op.media = 6; op.x = L->x_left; op.y = L->y; op.w = x0 + col_w - L->x_left; op.h = h;
        op.text = own(v, label); op.len = op.text ? strlen(op.text) : 0; op.path = NULL; op.font = font_for(L, 0); op.size = L->base;
        push_op(&v->ops, &v->nops, &v->capops, &op);
        L->y += h + 0.4f * lh;
        return 1;
    }
    kind = ex_embed_media_kind(name);
    if (!kind || !v->media.resolve || !v->media.resolve(v->media.user, name, path, sizeof path)) return 0;
    if (kind == 1) {
        int w = 0, h = 0, natural_w = 0, natural_h = 0;
        float scale = ex_renderer_scale(L->r), dw, dh;
        ExImageRef ref;
        if (sscanf(size, "%dx%d", &w, &h) != 2) { h = 0; w = atoi(size); }
        if (v->media.images) {
            ex_imagecache_get(v->media.images, L->r, path, (int)(col_w > 0 ? col_w : 512), &ref);
            if (ref.state == EX_IMAGE_READY) { natural_w = ref.src_w ? ref.src_w : ref.w; natural_h = ref.src_h ? ref.src_h : ref.h; }
        }
        if (!natural_w) { natural_w = 480; natural_h = 270; }                       /* until it is loaded */
        dw = w > 0 ? (float)w * scale : (float)natural_w * scale;
        if (dw > x0 + col_w - L->x_left) dw = x0 + col_w - L->x_left;
        dh = h > 0 && w > 0 ? (float)h * scale * dw / ((float)w * scale) : dw * (float)natural_h / (float)natural_w;
        if (h > 0 && w > 0 && dw < (float)w * scale) dh = dw * (float)h / (float)w;
        op.kind = OP_IMAGE; op.x = L->x_left; op.y = L->y; op.w = dw; op.h = dh; op.path = own(v, path); op.svg_w = (int)dw;
        push_op(&v->ops, &v->nops, &v->capops, &op);
        L->y += dh + 0.4f * line_height(L, L->base);
        (void)em;
        return 1;
    } else {
        float lh = line_height(L, L->base), h = lh * 2.6f;
        char label[900], target[900];
        const char *base = strrchr(path, '/');
        int st = kind == 2 && v->media.audio_state ? v->media.audio_state(v->media.user, path) : 0;
        base = base ? base + 1 : path;
        snprintf(label, sizeof label, "%s%s%s", kind == 2 ? (st == 2 ? "Pause  " : "Play  ") : kind == 3 ? "Video  " : kind == 4 ? "PDF  " : "Canvas  ", base, frag[0] && kind == 4 ? "  (" : "");
        if (frag[0] && kind == 4) { size_t n = strlen(label); snprintf(label + n, sizeof label - n, "%s)", frag); }
        snprintf(target, sizeof target, "%s%s%s", path, frag[0] ? "#" : "", frag);
        op.kind = OP_CARD; op.media = kind; op.x = L->x_left; op.y = L->y; op.w = x0 + col_w - L->x_left; op.h = kind == 4 && size[0] == 0 && frag[0] ? h : h;
        op.text = own(v, label); op.len = op.text ? strlen(op.text) : 0; op.font = font_for(L, 0); op.size = L->base;
        op.link = add_link(v, EX_RSK_EMBED, own(v, target));
        push_op(&v->ops, &v->nops, &v->capops, &op);
        L->y += h + 0.4f * lh;
        return 1;
    }
}

static const ExRBlock *blk(const ExReadingView *v, size_t i) { return ex_reading_block(v->model, i); }

static int hidden_by_fold(const ExReadingView *v, const ExRBlock *b) {
    int f;
    for (f = 0; f < b->nframes; f++) {
        int id = b->frame_id[f];
        if (b->frame_callout[f] < 0 || id < 0 || (size_t)id >= v->nclosed || !v->closed[id]) continue;
        if (b->kind == EX_RBK_CALLOUT_TITLE && f == b->nframes - 1) continue;    /* the shut callout's own title stays */
        return 1;                                                                /* anything inside it, a callout's title included (it showed before 2026-12-11) */
    }
    return 0;
}

static void find_after_layout(ExReadingView *v);
static void layout(ExReadingView *v, ExRenderer *r, float avail_w) {
    Lay L;
    size_t i, nb = v->model ? ex_reading_block_count(v->model) : 0;
    float scale = ex_renderer_scale(r), pad = 18.0f * scale, col_w, x0, em, lastgap;
    float readable = v->unlimited ? 1e9f : 720.0f * scale * (v->base_size > 0 ? v->base_size / 16.0f : 1.0f);   /* 45 em: as wide as the text is big (ISSUES 87; the slides' larger text is in base_size already) */
    free(v->ops); v->ops = NULL; v->nops = v->capops = 0;
    free(v->back); v->back = NULL; v->nback = v->capback = 0;
    v->ntcells = 0;
    free(v->htop); v->htop = nb ? malloc(nb * sizeof *v->htop) : NULL; v->nhtop = v->htop ? nb : 0;
    for (i = 0; i < v->nhtop; i++) v->htop[i] = -1.0f;
    for (i = 0; i < v->nowned; i++) free(v->owned[i]);
    v->nowned = 0;
    v->nlinks = 0;
    ex_mathcache_begin(v->math);   /* equations asked for in this layout stay; the others go */
    v->math_budget = 24; v->math_pending = 0;
    ex_diagcache_begin(v->dgc);
    v->dg_budget = 3; v->dg_pending = 0;
    memset(&L, 0, sizeof L);
    L.v = v; L.r = r; L.base = v->base_size; L.lh_mul = 1.35f;
    em = L.base * scale;
    if (v->inline_mode) { pad = 0; readable = 1e9f; }
    col_w = avail_w - 2 * pad;
    if (col_w > readable) col_w = readable;
    if (col_w < 120) col_w = 120;
    x0 = pad + (avail_w - 2 * pad - col_w) / 2.0f;
    if (v->inline_mode) x0 = 0;
    else if (x0 < (float)ex_editor_text_inset(r)) x0 = (float)ex_editor_text_inset(r);
    v->col_x = x0 - (float)ex_editor_text_inset(r); v->col_w = col_w + 2.0f * (float)ex_editor_text_inset(r);
    L.y = pad + v->head;
    lastgap = 0;
    {
    size_t tix = 0;                                                    /* the number of the next task box in the text, for a click on it (GitHub issue 7) */
    for (i = 0; i < nb; i++) {
        const ExRBlock *b = blk(v, i);
        size_t my_task = tix;
        if (b->task) tix++;
        float indent = (float)b->list_depth * em * 1.6f + (float)b->nframes * em * 1.0f, top = L.y, gap, bar_w = 3.0f * scale;
        int f;
        if (hidden_by_fold(v, b)) continue;
        L.x_left = x0 + indent;
        L.x_right = x0 + col_w;
        gap = b->list_depth > 0 && b->kind != EX_RBK_HEADING ? 0.25f * line_height(&L, L.base) : 0.6f * line_height(&L, L.base);
        L.x = L.x_left;
        switch (b->kind) {
        case EX_RBK_HEADING: {
            static const float sc[] = {1.0f, 1.8f, 1.5f, 1.3f, 1.15f, 1.05f, 1.0f};
            L.y += i > 0 ? 0.5f * line_height(&L, L.base) : 0;
            top = L.y;
            if (i < v->nhtop) v->htop[i] = top;
            flow(&L, b->spans, b->nspans, EX_RS_BOLD, sc[b->level >= 1 && b->level <= 6 ? b->level : 1], EX_COLOR_TEXT);
            break;
        }
        case EX_RBK_PARAGRAPH: case EX_RBK_CALLOUT_TITLE: {
            float ty = L.y;
            if (b->kind == EX_RBK_PARAGRAPH && layout_media(&L, b, x0, col_w, em)) break;
            if (b->marker) {                                           /* the bullet, number or box of a list item */
                Op m;
                float mw = em * 1.4f;
                memset(&m, 0, sizeof m);
                m.link = -1; m.toggle = -1;
                if (b->task) {
                    char num[24];
                    m.kind = OP_BOX; m.checked = b->task != 1; m.x = L.x_left - mw; m.y = ty; m.w = mw; m.h = line_height(&L, L.base); m.fg = EX_COLOR_ACCENT;
                    snprintf(num, sizeof num, "%zu:%d", my_task, b->task);    /* the number of the box and the state it was drawn in */
                    m.link = add_link(v, EX_RSK_TASK, own(v, num));
                }
                else { m.kind = OP_TEXT; m.text = b->marker; m.len = strlen(b->marker); m.font = font_for(&L, 0); m.size = L.base; m.fg = EX_COLOR_TEXT_MUTED; m.h = line_height(&L, L.base);
                       m.w = ex_text_measure(r, m.font, m.size, m.text, m.len); m.x = L.x_left - m.w - em * 0.4f; m.y = ty; }
                push_op(&v->ops, &v->nops, &v->capops, &m);
            }
            if (b->kind == EX_RBK_CALLOUT_TITLE) {
                int id = b->nframes > 0 ? b->frame_id[b->nframes - 1] : -1, fold = b->nframes > 0 ? b->frame_fold[b->nframes - 1] : 0;
                int ct = b->nframes > 0 ? b->frame_callout[b->nframes - 1] : 0;
                size_t first = v->nops;
                flow(&L, b->spans, b->nspans, EX_RS_BOLD, 1.0f, EX_COLOR_CALLOUT_NOTE + (ct >= 0 && ct < 13 ? ct : 0));
                if (fold) {
                    Op ch;
                    memset(&ch, 0, sizeof ch);
                    ch.kind = OP_CHEVRON; ch.x = x0 + col_w - em * 1.5f; ch.y = ty; ch.w = em; ch.h = line_height(&L, L.base); ch.fg = EX_COLOR_TEXT_MUTED;
                    ch.open = !(id >= 0 && (size_t)id < v->nclosed && v->closed[id]); ch.toggle = id; ch.link = -1;
                    push_op(&v->ops, &v->nops, &v->capops, &ch);
                    { size_t k; for (k = first; k < v->nops - 1; k++) v->ops[k].toggle = id; }       /* the whole title toggles */
                }
            } else flow(&L, b->spans, b->nspans, 0, 1.0f, EX_COLOR_TEXT);
            break;
        }
        case EX_RBK_CODE: case EX_RBK_MATH: {
            const char *c = b->code ? b->code : "", *p = c;
            int math_err = 0;
            const char *dg_msg = NULL;
            if (b->kind == EX_RBK_CODE && b->lang && v->dgc && !strcasecmp_ascii(b->lang, "mermaid")) {   /* a Mermaid diagram: drawn, centered, shrunk to the column */
                ExFont *uf = ex_font_role(ex_renderer_fonts(r), EX_FONT_ROLE_TEXT, 0, 0);
                const ExDiagram *dg = uf ? diagram_for(v, uf, c, strlen(c)) : NULL;
                if (dg && !ex_diagram_error(dg)) {
                    float demi = L.base * scale, dw = ex_diagram_width(dg) * demi, dh = ex_diagram_height(dg) * demi, avail = x0 + col_w - L.x_left, fit = dw > avail ? avail / dw : 1.0f, dpad = 0.4f * em;
                    Op op;
                    memset(&op, 0, sizeof op);
                    op.kind = OP_DIAGRAM; op.diag = dg; op.size = L.base * fit; op.w = dw * fit; op.h = dh * fit; op.x = L.x_left + (avail - op.w) / 2.0f; op.y = L.y + dpad;
                    op.fg = EX_COLOR_TEXT; op.bg = -1; op.link = -1; op.toggle = -1;
                    push_op(&v->ops, &v->nops, &v->capops, &op);
                    {   /* its nodes that are links: `class A internal-link` (a note) and `click A href "..."` */
                        size_t li, nl = ex_diagram_link_count(dg);
                        float px = demi * fit;
                        for (li = 0; li < nl; li++) {
                            float lx, ly, lw, lh;
                            const char *target;
                            int external;
                            Op hot;
                            if (!ex_diagram_link(dg, li, &lx, &ly, &lw, &lh, &target, &external) || !(target = own(v, target))) continue;
                            memset(&hot, 0, sizeof hot);
                            hot.kind = OP_HOT; hot.x = op.x + lx * px; hot.y = op.y + ly * px; hot.w = lw * px; hot.h = lh * px; hot.fg = -1; hot.bg = -1; hot.toggle = -1;
                            hot.link = add_link(v, external ? EX_RSK_LINK_EXTERNAL : EX_RSK_LINK_INTERNAL, target);
                            push_op(&v->ops, &v->nops, &v->capops, &hot);
                        }
                    }
                    L.y += op.h + 2.0f * dpad;
                    break;
                }
                if (dg) dg_msg = ex_diagram_error(dg);
            }
            if (b->kind == EX_RBK_MATH && v->math) {   /* display math: centered, in the text color; a formula that cannot be laid out stays as source in the error color */
                ExFont *mf = ex_font_builtin(ex_renderer_fonts(r), EX_FONT_MATH);
                const ExMath *m = mf ? math_for(v, mf, c, strlen(c), 1) : NULL;
                if (m && !ex_math_error(m)) {
                    float msize = L.base * 1.1f, mem = msize * scale, mw = ex_math_width(m) * mem, mh = (ex_math_ascent(m) + ex_math_descent(m)) * mem, mpad = 0.5f * em;
                    float avail = x0 + col_w - L.x_left;
                    Op op;
                    memset(&op, 0, sizeof op);
                    op.kind = OP_MATH; op.x = L.x_left + (mw < avail ? (avail - mw) / 2.0f : 0.0f); op.y = L.y + mpad; op.w = mw; op.h = mh; op.math = m; op.size = msize;
                    op.base_y = ex_math_ascent(m) * mem; op.fg = EX_COLOR_TEXT; op.bg = -1; op.link = -1; op.toggle = -1; op.flags = mw > avail ? 0x1000u : 0u;
                    if (mw > avail) { op.x = L.x_left; op.w = avail; }
                    push_op(&v->ops, &v->nops, &v->capops, &op);
                    L.y += mh + 2.0f * mpad;
                    break;
                }
                math_err = m != NULL;
            }
            float size = L.base * 0.95f, lh = line_height(&L, size), padc = 0.5f * em, y = L.y + padc;
            ExFont *font = ex_font_role(ex_renderer_fonts(r), EX_FONT_ROLE_MONO, 0, 0);
            Op bg;
            size_t lines = 1;
            const char *q;
            for (q = c; *q; q++) if (*q == '\n') lines++;
            memset(&bg, 0, sizeof bg);
            bg.kind = OP_RECT; bg.x = L.x_left; bg.y = L.y; bg.w = x0 + col_w - L.x_left; bg.h = (float)lines * lh + 2 * padc; bg.bg = EX_COLOR_CODE_BACKGROUND; bg.link = -1; bg.toggle = -1;
            push_op(&v->back, &v->nback, &v->capback, &bg);
            for (;;) {
                const char *e = strchr(p, '\n');
                size_t n = e ? (size_t)(e - p) : strlen(p);
                Op op;
                memset(&op, 0, sizeof op);
                op.kind = OP_TEXT; op.x = L.x_left + padc; op.y = y; op.w = x0 + col_w - L.x_left - 2 * padc; op.h = lh; op.text = p; op.len = n; op.font = font; op.size = size;
                op.fg = math_err || dg_msg ? EX_COLOR_ERROR : EX_COLOR_CODE_TEXT; op.link = -1; op.toggle = -1; op.flags = EX_RS_CODE | 0x1000;      /* 0x1000: clip to its width, never wrap */
                push_op(&v->ops, &v->nops, &v->capops, &op);
                y += lh;
                if (!e) break;
                p = e + 1;
            }
            L.y += (float)lines * lh + 2 * padc;
            if (dg_msg) {   /* why the diagram is shown as its source */
                char msg[200];
                Op mo;
                snprintf(msg, sizeof msg, "Mermaid: %s", dg_msg);
                memset(&mo, 0, sizeof mo);
                mo.kind = OP_TEXT; mo.x = L.x_left; mo.y = L.y; mo.w = x0 + col_w - L.x_left; mo.h = lh; mo.text = own(v, msg); mo.len = strlen(msg); mo.font = font_for(&L, 0); mo.size = L.base * 0.9f;
                mo.fg = EX_COLOR_TEXT_MUTED; mo.bg = -1; mo.link = -1; mo.toggle = -1; mo.flags = 0x1000;
                if (mo.text) { push_op(&v->ops, &v->nops, &v->capops, &mo); L.y += lh; }
            }
            break;
        }
        case EX_RBK_HR: {
            Op op;
            memset(&op, 0, sizeof op);
            op.kind = OP_RULE; op.x = x0; op.y = L.y + 0.4f * line_height(&L, L.base); op.w = col_w; op.h = 1.5f * scale; op.fg = EX_COLOR_BORDER; op.link = -1; op.toggle = -1;
            push_op(&v->ops, &v->nops, &v->capops, &op);
            L.y += 0.8f * line_height(&L, L.base);
            break;
        }
        case EX_RBK_FOOTNOTES_TITLE: {
            Op op;
            static const ExRSpan title = {EX_RSK_TEXT, EX_RS_BOLD, (char *)"Footnotes", NULL};
            L.y += line_height(&L, L.base);
            memset(&op, 0, sizeof op);
            op.kind = OP_RULE; op.x = x0; op.y = L.y; op.w = col_w; op.h = 1.5f * scale; op.fg = EX_COLOR_BORDER; op.link = -1; op.toggle = -1;
            push_op(&v->ops, &v->nops, &v->capops, &op);
            L.y += 0.4f * line_height(&L, L.base);
            top = L.y;
            flow(&L, &title, 1, EX_RS_BOLD, 1.0f, EX_COLOR_TEXT_MUTED);
            break;
        }
        case EX_RBK_TABLE_ROW: {
            /* the table's rows are laid out together, so the columns line up */
            size_t j = i, rows, k, cols = 0, c;
            float *cw, *mw, total = 0, rowh = line_height(&L, L.base) + 0.5f * em, y = L.y, avail_t = x0 + col_w - L.x_left;
            while (j < nb && blk(v, j)->kind == EX_RBK_TABLE_ROW && blk(v, j)->nframes == b->nframes) j++;
            rows = j - i;
            for (k = i; k < j; k++) if (blk(v, k)->ncells > cols) cols = blk(v, k)->ncells;
            cw = calloc(cols ? cols : 1, sizeof *cw);
            mw = calloc(cols ? cols : 1, sizeof *mw);
            if (!cw || !mw) { free(cw); free(mw); break; }
            for (k = i; k < j; k++) {
                const ExRBlock *rb = blk(v, k);
                for (c = 0; c < rb->ncells; c++) {
                    float wcell = 0;
                    size_t q;
                    for (q = 0; q < rb->cells[c].n; q++) {
                        const char *tx = rb->cells[c].spans[q].text ? rb->cells[c].spans[q].text : "";
                        wcell += ex_text_measure(r, font_for(&L, rb->cells[c].spans[q].style | (rb->header_row ? EX_RS_BOLD : 0)), L.base, tx, strlen(tx));
                    }
                    wcell += em;
                    if (wcell > cw[c]) cw[c] = wcell;
                    for (q = 0; q < rb->cells[c].n; q++) {                 /* the widest word of the column: a cell is not made narrower than that while it can wrap */
                        const char *tx = rb->cells[c].spans[q].text ? rb->cells[c].spans[q].text : "";
                        size_t a = 0, tl = strlen(tx);
                        ExFont *tf = font_for(&L, rb->cells[c].spans[q].style | (rb->header_row ? EX_RS_BOLD : 0));
                        while (a < tl) {
                            size_t z = a;
                            float ww;
                            while (z < tl && tx[z] != ' ' && tx[z] != '\n') z++;
                            ww = z > a ? ex_text_measure(r, tf, L.base, tx + a, z - a) + em : 0;
                            if (ww > mw[c]) mw[c] = ww;
                            a = z + 1;
                        }
                    }
                }
            }
            for (c = 0; c < cols; c++) { if (cw[c] <= em + 0.5f) cw[c] = 4.0f * em; if (mw[c] > cw[c]) mw[c] = cw[c]; total += cw[c]; }     /* a column with nothing in it (a table just inserted) is still wide enough to see and to click in */
            if (total > avail_t) {
                /* too wide for the page: every column keeps its widest word whole, and what is left is shared in proportion to what each column would still want, so a short key column is not squeezed with a long value */
                float minsum = 0, want = 0, room;
                for (c = 0; c < cols; c++) { minsum += mw[c]; want += cw[c] - mw[c]; }
                if (minsum >= avail_t) { for (c = 0; c < cols; c++) cw[c] = mw[c] * avail_t / minsum; }
                else {
                    room = avail_t - minsum;
                    for (c = 0; c < cols; c++) cw[c] = mw[c] + (want > 0 ? (cw[c] - mw[c]) * room / want : 0);
                }
                total = avail_t;
            }
            for (k = i; k < j; k++) {
                const ExRBlock *rb = blk(v, k);
                float x = L.x_left, rh = rowh;
                size_t tc0 = v->ntcells, ti;
                Op line;
                memset(&line, 0, sizeof line);
                line.kind = OP_RULE; line.x = L.x_left; line.y = y; line.w = total; line.h = 1.0f * scale; line.fg = EX_COLOR_BORDER; line.link = -1; line.toggle = -1;
                push_op(&v->ops, &v->nops, &v->capops, &line);
                for (c = 0; c < rb->ncells; c++) {
                    size_t q;
                    float xx = x + 0.5f * em / 2.0f, wnat = em;
                    int wraps;
                    for (q = 0; q < rb->cells[c].n; q++) {
                        const char *tx = rb->cells[c].spans[q].text ? rb->cells[c].spans[q].text : "";
                        wnat += ex_text_measure(r, font_for(&L, rb->cells[c].spans[q].style | (rb->header_row ? EX_RS_BOLD : 0)), L.base, tx, strlen(tx));
                    }
                    wraps = wnat > cw[c] + 0.5f;
                    if (wraps) {                                           /* a cell that does not fit on one line wraps inside its column, from its top; the row is as high as its tallest cell */
                        size_t n0 = v->nops, oi;
                        float save_l = L.x_left, save_r = L.x_right, save_y = L.y;
                        L.x_left = x + 0.25f * em; L.x_right = x + cw[c] - 0.25f * em; L.y = y + 0.5f * em;
                        flow(&L, rb->cells[c].spans, rb->cells[c].n, rb->header_row ? EX_RS_BOLD : 0, 1.0f, EX_COLOR_TEXT);
                        if (L.y - y > rh) rh = L.y - y;
                        for (oi = n0; oi < v->nops; oi++) {                /* a word wider than the column is cut at its edge, as an unwrapped cell's text is */
                            Op *wo = &v->ops[oi];
                            wo->flags |= 0x1000;
                            if (wo->x + wo->w > x + cw[c]) wo->w = x + cw[c] > wo->x ? x + cw[c] - wo->x : 0;
                        }
                        L.x_left = save_l; L.x_right = save_r; L.y = save_y;
                    }
                    for (q = 0; q < (wraps ? 0 : rb->cells[c].n); q++) {
                        const ExRSpan *s = &rb->cells[c].spans[q];
                        Op op;
                        unsigned st = s->style | (rb->header_row ? EX_RS_BOLD : 0);
                        const char *tx = s->text ? s->text : "";
                        float w = ex_text_measure(r, font_for(&L, st), L.base, tx, strlen(tx));
                        if (s->kind == EX_RSK_BREAK) continue;
                        memset(&op, 0, sizeof op);
                        op.kind = OP_TEXT; op.x = xx; op.y = y + 0.25f * em; op.w = w; op.h = rowh; op.text = tx; op.len = strlen(tx); op.font = font_for(&L, st); op.size = L.base;
                        op.fg = (s->kind == EX_RSK_LINK_EXTERNAL || s->kind == EX_RSK_LINK_INTERNAL) ? EX_COLOR_LINK : EX_COLOR_TEXT; op.flags = st | ((s->kind == EX_RSK_LINK_EXTERNAL || s->kind == EX_RSK_LINK_INTERNAL) ? EX_RS_UNDERLINE : 0) | 0x1000;
                        op.link = (s->kind == EX_RSK_LINK_EXTERNAL || s->kind == EX_RSK_LINK_INTERNAL) ? add_link(v, s->kind, s->target) : -1; op.toggle = -1; op.bg = -1;       /* no box behind the text: the header row's shade shows through */
                        if (rb->cells[c].align == 2) op.x = x + (cw[c] - w) / 2.0f; else if (rb->cells[c].align == 3) op.x = x + cw[c] - w - 0.25f * em;
                        if (xx + w > x + cw[c]) op.w = x + cw[c] - xx;
                        push_op(&v->ops, &v->nops, &v->capops, &op);
                        xx += w;
                    }
                    if (v->ntcells == v->captc) {                          /* where this cell is, for the editor that draws the table (W5) */
                        size_t nc = v->captc ? v->captc * 2 : 32;
                        struct TCell *nt = realloc(v->tcells, nc * sizeof *nt);
                        if (nt) { v->tcells = nt; v->captc = nc; }
                    }
                    if (v->ntcells < v->captc) { struct TCell *tc = &v->tcells[v->ntcells++]; tc->x = x; tc->y = y; tc->w = cw[c]; tc->h = rowh; tc->row = (int)(k - i); tc->col = (int)c; }
                    x += cw[c];
                }
                for (ti = tc0; ti < v->ntcells; ti++) v->tcells[ti].h = rh;      /* every cell of the row is as high as the row */
                {   /* a grid as a spreadsheet draws it: a line on the left of every column and at the right edge, and the header row shaded */
                    Op vl;
                    float vx = L.x_left;
                    memset(&vl, 0, sizeof vl);
                    vl.kind = OP_RULE; vl.y = y; vl.w = 1.0f * scale; vl.h = rh; vl.fg = EX_COLOR_BORDER; vl.link = -1; vl.toggle = -1;
                    for (c = 0; c <= cols; c++) {
                        vl.x = c == cols ? L.x_left + total - 1.0f * scale : vx;
                        push_op(&v->ops, &v->nops, &v->capops, &vl);
                        if (c < cols) vx += cw[c];
                    }
                    if (rb->header_row) {
                        Op hb;
                        memset(&hb, 0, sizeof hb);
                        hb.kind = OP_RECT; hb.x = L.x_left; hb.y = y; hb.w = total; hb.h = rh; hb.bg = EX_COLOR_SURFACE; hb.link = -1; hb.toggle = -1;
                        push_op(&v->back, &v->nback, &v->capback, &hb);
                    }
                }
                y += rh;
            }
            { Op line; memset(&line, 0, sizeof line); line.kind = OP_RULE; line.x = L.x_left; line.y = y - 1.0f * scale; line.w = total; line.h = 1.0f * scale; line.fg = EX_COLOR_BORDER; line.link = -1; line.toggle = -1; push_op(&v->ops, &v->nops, &v->capops, &line); }
            L.y = y + v->foot_em * em;
            free(cw); free(mw);
            (void)rows;
            i = j - 1;
            break;
        }
        }
        /* the quote bars and the tint of a callout behind this block */
        for (f = 0; f < b->nframes; f++) {
            Op d;
            float fx = x0 + (float)f * em * 1.0f;
            memset(&d, 0, sizeof d);
            d.link = -1; d.toggle = -1;
            if (b->frame_callout[f] >= 0) {
                d.kind = OP_RECT; d.x = fx; d.y = top - gap / 2.0f; d.w = x0 + col_w - fx; d.h = L.y - top + gap; d.bg = EX_COLOR_CALLOUT_NOTE + (b->frame_callout[f] % 13); d.alpha = 34;
                push_op(&v->back, &v->nback, &v->capback, &d);
            }
            d.kind = OP_RECT; d.x = fx; d.y = top - gap / 2.0f; d.w = bar_w; d.h = L.y - top + gap; d.alpha = 0;
            d.bg = b->frame_callout[f] >= 0 ? EX_COLOR_CALLOUT_NOTE + (b->frame_callout[f] % 13) : EX_COLOR_ACCENT;
            push_op(&v->back, &v->nback, &v->capback, &d);
        }
        L.y += gap;
        lastgap = gap;
    }
    }
    v->content_h = v->inline_mode ? L.y - lastgap : L.y + pad;      /* a block of an editor has no air after its last block: the editor leaves its own */
    v->laid_vh = v->vh;
    if (v->vcenter && !v->inline_mode && v->vh > 0 && v->content_h < v->vh) {   /* the page in the middle of the window, top to bottom (ISSUES 71) */
        float dy = (v->vh - v->content_h) / 2.0f;
        size_t k;
        for (k = 0; k < v->nops; k++) v->ops[k].y += dy;
        for (k = 0; k < v->nback; k++) v->back[k].y += dy;
        for (k = 0; k < v->ntcells; k++) v->tcells[k].y += dy;
        for (k = 0; k < v->nhtop; k++) if (v->htop[k] >= 0) v->htop[k] += dy;
        v->content_h = v->vh;
    }
    v->laid_w = avail_w;
    v->laid_scale = scale;
    v->laid_base = v->base_size;
    v->laid_fgen = ex_fontlib_generation(ex_renderer_fonts(r));
    v->dirty = v->math_pending || v->dg_pending;
    if (v->dirty) ex_ui_request_frame();     /* equations and diagrams left for the next frame: lay out again then */
    if (v->want_heading && v->vh > 0) {                                     /* a link to a heading of this page was followed: its top, a little below the window's top */
        size_t k, nbk = v->model ? ex_reading_block_count(v->model) : 0;
        for (k = 0; k < nbk && k < v->nhtop; k++) {
            const ExRBlock *hb = blk(v, k);
            if (hb->kind == EX_RBK_HEADING && v->htop[k] >= 0 && heading_is(hb, v->want_heading)) {
                float to = v->htop[k] - 8.0f * ex_renderer_scale(r), mx = v->content_h > v->vh ? v->content_h - v->vh : 0;
                v->scroll = to < 0 ? 0 : to > mx ? mx : to; v->scroll_pend = 0; v->want_scroll = 0;
                break;
            }
        }
        free(v->want_heading); v->want_heading = NULL;
    }
    if (v->want_scroll > 0 && v->vh > 0 && v->content_h > v->vh) { v->scroll = v->want_scroll; v->want_scroll = 0; v->scroll_pend = 0; }    /* the position of the last session, once there is room for it */
    clamp_scroll(v);
    find_after_layout(v);                    /* the text of the page as drawn, for a find that is open (W9) */
}

/* ---- find in the page (W9; docs/formats.md, View state that stays) ----
 * The text searched is the text the page draws: the words of the text ops in reading order, a line break where the next op starts a new row and the last one did
 * not end in a blank (a block, a hard break, a row of a code block or table), a space where a gap on the same row is wider than a word space (the cells of a table).
 * It is made from the ops after every layout while a find is open, and the matches only when it differs from the last text or the pattern changed. */

static void find_drop_text(ExReadingView *v) {
    free(v->ftext); v->ftext = NULL; v->flen = 0;
    free(v->fstart); v->fstart = NULL; v->nfstart = 0;
    free(v->fidx); v->fidx = NULL; v->nfidx = 0;
}

/* Builds the text and the op offsets into *text, *start and *idx. 0 if memory ran out. */
static int find_text(const ExReadingView *v, char **text, size_t *tlen, size_t **start, size_t **idx, size_t *nidx) {
    size_t i, total = 0, n = 0, ni = 0;
    const Op *prev = NULL;
    char *t;
    size_t *fs, *fi;
    for (i = 0; i < v->nops; i++) if (v->ops[i].kind == OP_TEXT && v->ops[i].text && v->ops[i].len) total += v->ops[i].len + 1;
    t = malloc(total + 1);
    fs = malloc((v->nops ? v->nops : 1) * sizeof *fs);
    fi = malloc((v->nops ? v->nops : 1) * sizeof *fi);
    if (!t || !fs || !fi) { free(t); free(fs); free(fi); return 0; }
    for (i = 0; i < v->nops; i++) {
        const Op *o = &v->ops[i];
        fs[i] = NOPOS;
        if (o->kind != OP_TEXT || !o->text || !o->len) continue;
        if (prev) {
            char last = n ? t[n - 1] : 0;
            if (fabsf(o->y - prev->y) > o->h * 0.5f) { if (last != ' ' && last != '\n') t[n++] = '\n'; }
            else if (last != ' ' && last != '\n' && o->x - (prev->x + prev->w) > o->h * 0.3f) t[n++] = ' ';
        }
        fs[i] = n;
        fi[ni++] = i;
        memcpy(t + n, o->text, o->len);
        n += o->len;
        prev = o;
    }
    t[n] = 0;
    *text = t; *tlen = n; *start = fs; *idx = fi; *nidx = ni;
    return 1;
}

static void find_matches(ExReadingView *v) {
    size_t pos = 0, s, e;
    v->nfm = 0; v->ferr = 0;
    if (!v->find || !v->ftext) return;
    while (pos <= v->flen && v->nfm < FIND_MAX) {
        ExFindResult r = ex_find_next(v->find, v->ftext, v->flen, pos, &s, &e);
        if (r == EX_FIND_LIMIT) { v->ferr = 1; break; }
        if (r != EX_FIND_MATCH) break;
        if (e > s) {
            if (v->nfm == v->capfm) {
                size_t nc = v->capfm ? v->capfm * 2 : 64;
                void *p = realloc(v->fm, nc * sizeof *v->fm);
                if (!p) break;
                v->fm = p; v->capfm = nc;
            }
            v->fm[v->nfm][0] = s; v->fm[v->nfm][1] = e; v->nfm++;
        }
        pos = e > s ? e : s + 1;
    }
}

/* The op that holds byte `off` of the text (the last one that starts at or before it). */
static size_t find_op_at(const ExReadingView *v, size_t off) {
    size_t lo = 0, hi = v->nfidx;
    while (lo + 1 < hi) {
        size_t mid = (lo + hi) / 2;
        if (v->fstart[v->fidx[mid]] <= off) lo = mid; else hi = mid;
    }
    return v->fidx[lo];
}

/* Scrolls so that the current match is on screen: only when it is not, and then a third of the way down. */
static void find_reveal(ExReadingView *v) {
    const Op *o;
    if (v->fcur < 0 || (size_t)v->fcur >= v->nfm || !v->nfidx || v->vh <= 0) return;
    o = &v->ops[find_op_at(v, v->fm[v->fcur][0])];
    if (o->y >= v->scroll && o->y + o->h <= v->scroll + v->vh) return;
    v->scroll = o->y - v->vh / 3.0f;
    v->scroll_pend = 0;
    clamp_scroll(v);
}

static void find_set_current(ExReadingView *v, long k) {
    v->fcur = k;
    v->fcur_start = k >= 0 && (size_t)k < v->nfm ? v->fm[k][0] : NOPOS;
    v->fgen++;
}

/* The first match at or below the top of the page (else the first of the page); the last one above it when dir < 0 (else the last). */
static long find_from_top(const ExReadingView *v, int dir) {
    size_t k;
    long below = -1, above = -1;
    for (k = 0; k < v->nfm; k++) {
        const Op *o = &v->ops[find_op_at(v, v->fm[k][0])];
        if (o->y + o->h > v->scroll) { below = (long)k; break; }
        above = (long)k;
    }
    if (dir >= 0) return below >= 0 ? below : 0;
    return above >= 0 ? above : (long)v->nfm - 1;
}

/* The text and the matches after a layout (or a new pattern when the layout is current). */
static void find_rebuild(ExReadingView *v) {
    char *t; size_t tl, *fs, *fi, ni, old_n = v->nfm;
    long old_cur = v->fcur;
    int same;
    if (!v->find) return;
    if (!find_text(v, &t, &tl, &fs, &fi, &ni)) return;
    same = !v->fdirty && v->ftext && tl == v->flen && memcmp(t, v->ftext, tl) == 0;
    free(v->fstart); free(v->fidx);
    v->fstart = fs; v->nfstart = v->nops; v->fidx = fi; v->nfidx = ni;
    if (same) { free(t); return; }                                                  /* the same text, the same matches: only the places changed */
    free(v->ftext);
    v->ftext = t; v->flen = tl;
    v->fdirty = 0;
    find_matches(v);
    if (v->fcur_start != NOPOS && !v->fwant) {                                      /* keep the current match: its number when there are as many as before, else the first at or after where it was */
        size_t k;
        long keep = -1;
        if (v->nfm == old_n && old_cur >= 0) keep = old_cur;
        else for (k = 0; k < v->nfm; k++) if (v->fm[k][0] >= v->fcur_start) { keep = (long)k; break; }
        find_set_current(v, keep);
    } else if (v->fwant && v->nfm) {
        find_set_current(v, find_from_top(v, 1));
        find_reveal(v);
        v->fwant = 0;
    } else {
        find_set_current(v, -1);
        if (!v->nfm) v->fwant = 0;
    }
    v->fgen++;
}

static void find_after_layout(ExReadingView *v) { if (v->find) find_rebuild(v); }

void ex_readingview_set_find(ExReadingView *v, ExFind *f) {
    if (!v) return;
    v->find = f;
    v->fgen++;
    v->nfm = 0; v->ferr = 0; v->fcur = -1; v->fcur_start = NOPOS; v->fwant = 0;
    if (!f) { find_drop_text(v); return; }
    v->fdirty = 1; v->fwant = 1;
    if (!v->dirty && v->laid_w > 0) find_rebuild(v);                               /* the page is laid out: the matches now */
    ex_ui_request_frame();                                                          /* else after the next layout */
}

size_t ex_readingview_find_count(const ExReadingView *v) { return v ? v->nfm : 0; }
size_t ex_readingview_find_current(const ExReadingView *v) { return v && v->fcur >= 0 ? (size_t)v->fcur + 1 : 0; }
int ex_readingview_find_failed(const ExReadingView *v) { return v ? v->ferr : 0; }
unsigned long ex_readingview_find_generation(const ExReadingView *v) { return v ? v->fgen : 0; }
const char *ex_readingview_find_text(const ExReadingView *v, size_t *len) { if (len) *len = v ? v->flen : 0; return v && v->ftext ? v->ftext : ""; }
int ex_readingview_find_match(const ExReadingView *v, size_t i, size_t *start, size_t *end) {
    if (!v || i >= v->nfm) return 0;
    if (start) *start = v->fm[i][0];
    if (end) *end = v->fm[i][1];
    return 1;
}

/* The first band of match i in window coordinates (for tests: where it is drawn). 1 if there is such a match on a laid-out page. */
/* The middle of the nth place (from 1) where a drawn line of text holds `text`, in window pixels, for the QA scripts' click-text; 0 when none. */
int ex_readingview_text_point(const ExReadingView *v, ExRenderer *r, const char *text, int nth, float *x, float *y) {
    size_t i, n = text ? strlen(text) : 0;
    int seen = 0;
    if (!v || !r || !n) return 0;
    for (i = 0; i < v->nops; i++) {
        const Op *o = &v->ops[i];
        size_t k;
        if (o->kind != OP_TEXT || !o->text || !o->len) continue;
        for (k = 0; k < o->len; k++) {
            size_t m = o->len - k < n ? o->len - k : n, got = m, j = i + 1;
            if (memcmp(o->text + k, text, m)) continue;
            while (got < n && j < v->nops) {   /* the rest in the ops that follow (a word is an op of its own): a space between them is not drawn */
                const Op *p = &v->ops[j];
                size_t t;
                if (p->kind != OP_TEXT || !p->text) break;
                if (text[got] == ' ' && (p->len == 0 || p->text[0] != ' ')) got++;
                t = p->len < n - got ? p->len : n - got;
                if (memcmp(p->text, text + got, t)) break;
                got += t; j++;
            }
            if (got < n) continue;
            if (++seen < (nth > 0 ? nth : 1)) continue;
            {
                float x0 = k ? ex_text_measure(r, o->font, o->size, o->text, k) : 0.0f, x1 = ex_text_measure(r, o->font, o->size, o->text, k + m);
                *x = v->vx + o->x + (x0 + x1) / 2.0f;
                *y = v->vy + o->y - v->scroll + o->h / 2.0f;
                return 1;
            }
        }
    }
    return 0;
}

int ex_readingview_find_rect(const ExReadingView *v, ExRenderer *r, size_t i, float *x, float *y, float *w, float *h) {
    const Op *o;
    size_t a, b, ms, me;
    float x0, x1;
    if (!v || !r || i >= v->nfm || !v->nfidx) return 0;
    o = &v->ops[find_op_at(v, v->fm[i][0])];
    a = v->fstart[find_op_at(v, v->fm[i][0])]; b = a + o->len;
    ms = v->fm[i][0] > a ? v->fm[i][0] : a; me = v->fm[i][1] < b ? v->fm[i][1] : b;
    if (me <= ms) return 0;
    x0 = ms > a ? ex_text_measure(r, o->font, o->size, o->text, ms - a) : 0.0f;
    x1 = me >= b ? o->w : ex_text_measure(r, o->font, o->size, o->text, me - a);
    if (x) *x = v->vx + o->x + x0;
    if (y) *y = v->vy + o->y - v->scroll;
    if (w) *w = x1 - x0;
    if (h) *h = o->h;
    return 1;
}

int ex_readingview_find_step(ExReadingView *v, int dir) {
    if (!v || !v->find || !v->nfm) return 0;
    if (v->fcur < 0) find_set_current(v, find_from_top(v, dir));
    else find_set_current(v, dir >= 0 ? (v->fcur + 1) % (long)v->nfm : (v->fcur + (long)v->nfm - 1) % (long)v->nfm);
    find_reveal(v);
    return 1;
}

/* Draws the matches that overlap a text op, behind its text; the current one in the selection color. */
static void find_draw(const ExReadingView *v, ExRenderer *r, const ExTheme *t, const Op *o, size_t i, float x, float y) {
    size_t a, b, lo = 0, hi = v->nfm, k;
    if (i >= v->nfstart || v->fstart[i] == NOPOS) return;
    a = v->fstart[i]; b = a + o->len;
    while (lo < hi) { size_t mid = (lo + hi) / 2; if (v->fm[mid][1] > a) hi = mid; else lo = mid + 1; }      /* the first match that ends after the op starts */
    for (k = lo; k < v->nfm && v->fm[k][0] < b; k++) {
        size_t ms = v->fm[k][0] > a ? v->fm[k][0] : a, me = v->fm[k][1] < b ? v->fm[k][1] : b;
        float x0, x1;
        if (me <= ms) continue;
        x0 = ms > a ? ex_text_measure(r, o->font, o->size, o->text, ms - a) : 0.0f;
        x1 = me >= b ? o->w : ex_text_measure(r, o->font, o->size, o->text, me - a);
        ex_fill_rect(r, x + x0, y, x1 - x0, o->h, ex_theme_color(t, (long)k == v->fcur ? EX_COLOR_SELECTION : EX_COLOR_HIGHLIGHT));
    }
}

/* ---- drawing and mouse ---- */

static void draw_page(ExReadingView *v, ExRenderer *r, const ExTheme *t, float base_size);
static int sb_geom(const ExReadingView *v, float scale, float *x, float *y, float *w, float *h, float *range, float *track);
void ex_readingview_draw(ExReadingView *v, ExRenderer *r, const ExTheme *t, float base_size) {
    float bx, by, bw, bh, range, track;
    draw_page(v, r, t, base_size);
    if (v->model && v->vw > 0 && !v->inline_mode && sb_geom(v, ex_renderer_scale(r), &bx, &by, &bw, &bh, &range, &track)) {
        ExColor c = ex_theme_color(t, EX_COLOR_TEXT_FAINT);
        c.a = v->sb_drag ? 200 : 120;
        ex_set_clip(r, (int)v->vx, (int)v->vy, (int)v->vw, (int)v->vh);
        ex_fill_round_rect(r, bx, by, bw, bh, bw / 2.0f, c);
    }
}
static void draw_page(ExReadingView *v, ExRenderer *r, const ExTheme *t, float base_size) {
    size_t i;
    float top, bottom;
    if (!v->model || v->vw <= 0) return;
    v->base_size = base_size > 0 ? base_size : 16.0f;
    if (v->media.images && ex_imagecache_version(v->media.images) != v->img_version) { v->img_version = ex_imagecache_version(v->media.images); v->dirty = 1; }
    if (v->dirty || fabsf(v->laid_w - v->vw) > 0.5f || v->laid_scale != ex_renderer_scale(r) || v->laid_base != v->base_size || v->laid_fgen != ex_fontlib_generation(ex_renderer_fonts(r)) || (v->vcenter && fabsf(v->laid_vh - v->vh) > 0.5f)) layout(v, r, v->vw);
    if (v->scroll_pend != 0.0f) {                                          /* the glide of the wheel */
        float step = fabsf(v->scroll_pend) < 2.0f ? v->scroll_pend : v->scroll_pend * 0.3f, before = v->scroll;
        v->scroll += step; clamp_scroll(v);
        v->scroll_pend -= step;
        if (v->scroll == before) v->scroll_pend = 0.0f;
        if (v->scroll_pend != 0.0f) ex_ui_request_frame();
    }
    top = v->scroll - 100.0f; bottom = v->scroll + v->vh + 100.0f;
    ex_set_clip(r, (int)v->vx, (int)v->vy, (int)v->vw, (int)v->vh);
    for (i = 0; i < v->nback; i++) {
        const Op *o = &v->back[i];
        ExColor c;
        if (o->y > bottom || o->y + o->h < top) continue;
        c = ex_theme_color(t, (ExColorToken)o->bg);
        if (o->alpha) c.a = (uint8_t)o->alpha;
        ex_fill_rect(r, v->vx + o->x, v->vy + o->y - v->scroll, o->w, o->h, c);
    }
    for (i = 0; i < v->nops; i++) {
        const Op *o = &v->ops[i];
        float x = v->vx + o->x, y = v->vy + o->y - v->scroll;
        if (o->y > bottom || o->y + o->h < top) continue;
        switch (o->kind) {
        case OP_TEXT: {
            ExColor col = ex_theme_color(t, (ExColorToken)o->fg);
            ExFontMetrics m;
            float ty = y;
            int clipped = (o->flags & 0x1000) != 0;
            if (o->bg >= 0) ex_fill_rect(r, x, y, o->w, o->h, ex_theme_color(t, (ExColorToken)o->bg));
            if (v->find && v->nfm) find_draw(v, r, t, o, i, x, y);
            if (ex_text_metrics(r, o->font, o->size, &m) == 0) ty = y + (o->h - (float)m.line_height) / 2.0f;
            if (clipped) ex_set_clip(r, (int)x, (int)v->vy, (int)(o->w + 1), (int)v->vh);
            ex_text_draw(r, o->font, o->size, x, ty, o->text, o->len, col);
            if (clipped) ex_set_clip(r, (int)v->vx, (int)v->vy, (int)v->vw, (int)v->vh);
            if (o->flags & EX_RS_UNDERLINE) ex_fill_rect(r, x, y + o->h * 0.88f, o->w, (float)ex_px(r, 1), col);
            if (o->flags & EX_RS_STRIKE) ex_fill_rect(r, x, y + o->h * 0.5f, o->w, (float)ex_px(r, 1), col);
            break;
        }
        case OP_DIAGRAM: ex_diagram_draw(r, t, o->diag, o->size, x, y); break;
        case OP_MATH: {
            ExColor col = ex_theme_color(t, (ExColorToken)o->fg);
            int clipped = (o->flags & 0x1000) != 0;
            if (clipped) ex_set_clip(r, (int)x, (int)v->vy, (int)(o->w + 1), (int)v->vh);
            ex_math_draw(r, o->math, o->size, x, y + o->base_y, col);
            if (clipped) ex_set_clip(r, (int)v->vx, (int)v->vy, (int)v->vw, (int)v->vh);
            break;
        }
        case OP_RULE: ex_fill_rect(r, x, y, o->w, o->h, ex_theme_color(t, (ExColorToken)o->fg)); break;
        case OP_BOX: {
            float side = o->h * 0.5f, bx = x + (o->w - side) / 2.0f - o->w * 0.1f, by = y + (o->h - side) / 2.0f, th = (float)ex_px(r, 1.5f);
            ExColor col = ex_theme_color(t, (ExColorToken)o->fg);
            ex_fill_rect(r, bx, by, side, th, col); ex_fill_rect(r, bx, by + side - th, side, th, col);
            ex_fill_rect(r, bx, by, th, side, col); ex_fill_rect(r, bx + side - th, by, th, side, col);
            if (o->checked) ex_fill_rect(r, bx + side * 0.25f, by + side * 0.25f, side * 0.5f, side * 0.5f, col);
            break;
        }
        case OP_CHEVRON: {
            ExColor col = ex_theme_color(t, (ExColorToken)o->fg);
            float s = o->h * 0.28f, cx = x + o->w / 2.0f, cy = y + o->h / 2.0f;
            if (o->open) ex_fill_triangle(r, cx - s, cy - s / 2, cx + s, cy - s / 2, cx, cy + s / 2, col);
            else ex_fill_triangle(r, cx - s / 2, cy - s, cx - s / 2, cy + s, cx + s / 2, cy, col);
            break;
        }
        case OP_IMAGE: {
            ExImageRef ref;
            ExColor mut = ex_theme_color(t, EX_COLOR_CODE_BACKGROUND);
            if (v->media.images && o->path) {
                ex_imagecache_get(v->media.images, r, o->path, o->svg_w, &ref);
                if (ref.state == EX_IMAGE_READY && ref.tex) { ex_texture_draw(r, ref.tex, 0, 0, 0, 0, x, y, o->w, o->h, 255, 1); break; }
                ex_fill_rect(r, x, y, o->w, o->h, mut);
                if (ref.state == EX_IMAGE_FAILED && ref.err) ex_text_draw(r, ex_font_role(ex_renderer_fonts(r), EX_FONT_ROLE_INTERFACE, 0, 0), v->base_size, x + 8.0f, y + 8.0f, ref.err, strlen(ref.err), ex_theme_color(t, EX_COLOR_TEXT_MUTED));
            }
            break;
        }
        case OP_CARD: {
            ExFontMetrics m;
            float ty = y + o->h / 2.0f;
            char fit[700];
            ex_fill_round_rect(r, x, y, o->w, o->h, 6.0f * ex_renderer_scale(r), ex_theme_color(t, EX_COLOR_CODE_BACKGROUND));
            ex_stroke_round_rect(r, x, y, o->w, o->h, 6.0f * ex_renderer_scale(r), 1.0f * ex_renderer_scale(r), ex_theme_color(t, EX_COLOR_BORDER));
            if (ex_text_metrics(r, o->font, o->size, &m) == 0) ty = y + (o->h - (float)m.line_height) / 2.0f;
            ex_text_fit(r, o->font, o->size, o->text, o->len, o->w - 24.0f * ex_renderer_scale(r), fit, sizeof fit);
            ex_text_draw(r, o->font, o->size, x + 12.0f * ex_renderer_scale(r), ty, fit, strlen(fit), ex_theme_color(t, o->media == 6 ? EX_COLOR_TEXT_MUTED : EX_COLOR_LINK));
            break;
        }
        case OP_RECT: case OP_HOT: break;
        }
    }
    ex_set_clip(r, 0, 0, -1, -1);
}

static const Op *hit(const ExReadingView *v, float x, float y) {
    size_t i;
    float px = x - v->vx, py = y - v->vy + v->scroll;
    for (i = 0; i < v->nops; i++) {
        const Op *o = &v->ops[i];
        if ((o->link < 0 && o->toggle < 0) || o->kind == OP_RECT) continue;
        if (px >= o->x && px < o->x + o->w && py >= o->y && py < o->y + o->h) return o;
    }
    return NULL;
}

int ex_readingview_internal_link_at(ExReadingView *v, float x, float y, char *target, size_t cap) {
    const Op *o = hit(v, x, y);
    if (!o || o->link < 0 || v->links[o->link].kind != EX_RSK_LINK_INTERNAL) return 0;
    snprintf(target, cap, "%s", v->links[o->link].target);
    return 1;
}

/* The scroll bar: a thin thumb at the right edge while the page is taller than the window. Returns 0 when there is none. */
static int sb_geom(const ExReadingView *v, float scale, float *x, float *y, float *w, float *h, float *range, float *track) {
    float total = v->content_h, thumb;
    if (v->vh <= 0 || total <= v->vh + 1.0f) return 0;
    thumb = v->vh * v->vh / total;
    if (thumb < 28.0f * scale) thumb = 28.0f * scale;
    if (thumb > v->vh) thumb = v->vh;
    *w = 6.0f * scale;
    *x = v->vx + v->vw - *w - 3.0f * scale;
    *h = thumb;
    *y = v->vy + (v->scroll / (total - v->vh)) * (v->vh - thumb);
    *range = total - v->vh; *track = v->vh - thumb;
    return 1;
}

int ex_readingview_mouse(ExReadingView *v, ExMouse kind, float x, float y) {
    const Op *o;
    {   /* the scroll bar takes a press in the strip at the right edge, and the drag that follows */
        float bx, by, bw, bh, range, track, scale = v->laid_scale > 0 ? v->laid_scale : 1.0f;
        if (kind == EX_MOUSE_DOWN && x >= v->vx + v->vw - 16.0f * scale && sb_geom(v, scale, &bx, &by, &bw, &bh, &range, &track)) {
            v->sb_drag = 1;
            v->sb_grab = y >= by && y < by + bh ? y - by : bh / 2.0f;
            if (!(y >= by && y < by + bh) && track > 0) { v->scroll = (y - v->sb_grab - v->vy) / track * range; clamp_scroll(v); }
            return 1;
        }
        if (v->sb_drag) {
            if (kind == EX_MOUSE_UP) v->sb_drag = 0;
            else if (kind == EX_MOUSE_DRAG && sb_geom(v, scale, &bx, &by, &bw, &bh, &range, &track) && track > 0) { v->scroll = (y - v->sb_grab - v->vy) / track * range; clamp_scroll(v); }
            return 1;
        }
    }
    o = hit(v, x, y);
    if (kind == EX_MOUSE_DOWN) {
        v->press_link = o ? o->link : -1;
        v->press_toggle = o ? o->toggle : -1;
        return o != NULL;
    }
    if (kind == EX_MOUSE_UP) {
        int link = v->press_link, tog = v->press_toggle;
        v->press_link = v->press_toggle = -1;
        if (o && o->link >= 0 && o->link == link && v->on_link) v->on_link(v->links[link].kind, v->links[link].target, v->link_user);
        else if (o && o->toggle >= 0 && o->toggle == tog && (size_t)tog < v->nclosed) { v->closed[tog] = !v->closed[tog]; remember_toggle(v, (size_t)tog); v->dirty = 1; }
    }
    return 1;
}
