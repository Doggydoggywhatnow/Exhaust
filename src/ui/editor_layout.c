#include <stdlib.h>
#include <string.h>

#include "editor_layout.h"

/* ---- per-byte attributes ---- */

typedef struct B {
    uint16_t f;                  /* LF_* */
    int8_t fg, bg;
    uint8_t scale;               /* index into k_scale */
    uint8_t hide;
    uint8_t subst;               /* 0 none; 1 bullet; 2 arrow; 3 checkbox; 4 checked box; 5 quote bar; 6 callout bar; 7 an inline equation (bar: 0 or 1, so two that touch stay apart; scale: 1 when it is $$...$$) */
    int8_t bar;                  /* the color token of a bar */
} B;

static const float k_scale[] = {1.0f, 2.0f, 1.6f, 1.37f, 1.25f, 1.12f, 1.0f, 0.75f};   /* 0 normal, 1..6 headings (the sizes of Obsidian: 2, 1.6, 1.37, 1.25, 1.12, 1), 7 small */
#define SCALE_SMALL 7

typedef struct Ctx {
    const LEnv *env;
    B *b;
    size_t ls, le, len;
    LLine *line;
    size_t alias_end;            /* inside a wikilink with an alias: the end of that wikilink */
    int in_quote;                /* the line is inside a block quote or a callout */
    int callout_level;           /* the callout type of that callout, or -1 */
    size_t nsel;
    struct TQ *tq;               /* every question asked of the selections, and its answer: the layout is the same while the answers are */
} Ctx;

typedef struct TQ { LTouch *v; size_t n, cap; int oom; } TQ;

static size_t imin(size_t a, size_t b) { return a < b ? a : b; }
static size_t imax(size_t a, size_t b) { return a > b ? a : b; }

/* Is a cursor or selection touching the closed range [a, b]? */
static int touched_doc(const ExDoc *d, size_t nsel, size_t a, size_t b) {
    size_t i;
    for (i = 0; i < nsel; i++) {
        ExSel s = ex_doc_sel(d, i);
        size_t lo = imin(s.anchor, s.head), hi = imax(s.anchor, s.head);
        if (lo <= b && hi >= a) return 1;
    }
    return 0;
}
static int touched(const Ctx *c, size_t a, size_t b) {
    int t = touched_doc(c->env->doc, c->nsel, a, b);
    TQ *q = c->tq;
    if (q && !q->oom) {
        if (q->n && q->v[q->n - 1].a == a && q->v[q->n - 1].b == b) return t;      /* the same question twice in a row */
        if (q->n == q->cap) {
            size_t nc = q->cap ? q->cap * 2 : 16;
            LTouch *p = realloc(q->v, nc * sizeof *p);
            if (!p) { q->oom = 1; return t; }
            q->v = p; q->cap = nc;
        }
        q->v[q->n].a = a; q->v[q->n].b = b; q->v[q->n].t = t;
        q->n++;
    }
    return t;
}

/* Would the selections of `doc` give this layout again? Every question the layout asked of the selections (is a cursor in this span?) is asked
 * again; the same answers make the same layout, so moving the caret through plain words of a long paragraph does not shape it again (ISSUES 151). */
int ll_same_selections(const LLine *l, const ExDoc *doc) {
    size_t i, nsel = doc ? ex_doc_sel_count(doc) : 0;
    if (!l->touch_ok) return 0;
    for (i = 0; i < l->ntouch; i++) if (touched_doc(doc, nsel, l->touch[i].a, l->touch[i].b) != l->touch[i].t) return 0;
    return 1;
}

static void put(Ctx *c, size_t from, size_t to, int fg, int bg, unsigned flags) {
    size_t i;
    if (from < c->ls) from = c->ls;
    if (to > c->le) to = c->le;
    for (i = from; i < to; i++) {
        B *x = &c->b[i - c->ls];
        if (fg >= 0) x->fg = (int8_t)fg;
        if (bg >= 0) x->bg = (int8_t)bg;
        x->f |= (uint16_t)flags;
    }
}

static void hide(Ctx *c, size_t from, size_t to, int on) {
    size_t i;
    if (from < c->ls) from = c->ls;
    if (to > c->le) to = c->le;
    for (i = from; i < to; i++) { c->b[i - c->ls].hide = (uint8_t)on; if (!on) c->b[i - c->ls].subst = 0; }
}

static void subst(Ctx *c, size_t from, size_t to, int kind, int bar) {
    size_t i;
    if (from < c->ls) from = c->ls;
    if (to > c->le) to = c->le;
    for (i = from; i < to; i++) { c->b[i - c->ls].hide = 0; c->b[i - c->ls].subst = (uint8_t)kind; c->b[i - c->ls].bar = (int8_t)bar; }
}

static void scale(Ctx *c, size_t from, size_t to, int idx) {
    size_t i;
    if (from < c->ls) from = c->ls;
    if (to > c->le) to = c->le;
    for (i = from; i < to; i++) c->b[i - c->ls].scale = (uint8_t)idx;
}

/* The kinds whose syntax is shown as it is, even in live preview (until their renderers exist). */
static int keeps_syntax(ExMdKind parent) {
    switch (parent) {
    case EX_MD_MATH_INLINE: case EX_MD_MATH_BLOCK: case EX_MD_EMBED: case EX_MD_IMAGE: case EX_MD_TABLE_ROW: case EX_MD_COMMENT_INLINE:
    case EX_MD_COMMENT_BLOCK: case EX_MD_FRONTMATTER: case EX_MD_TABLE: case EX_MD_CODE_INFO: return 1;
    default: return 0;
    }
}

/* Constructs whose syntax follows the line the cursor is on, not the construct's whole range. */
static int line_based(ExMdKind parent) {
    return parent == EX_MD_BLOCKQUOTE || parent == EX_MD_CALLOUT || parent == EX_MD_LIST_ITEM || parent == EX_MD_LIST || parent == EX_MD_FOOTNOTE_DEF;
}

static int is_active(const Ctx *c, const ExMdSpan *sp) {
    if (!c->env->live) return 1;                                  /* source mode shows everything */
    if (line_based(sp->parent_kind)) return touched(c, c->ls, c->le);
    return touched(c, sp->parent_start, sp->parent_end);
}

/* An inline HTML tag in live preview (2026-12-10): a tag goes, and what an element of a known kind holds takes its style (`<b>` bold, `<i>` italic,
 * `<u>` underlined, `<s>` struck, `<mark>` highlighted, `<code>` and `<kbd>` code, `<sub>` and `<sup>` small); a caret anywhere in the element shows
 * its source. The closing tag must be on the same line; an inline comment `<!-- -->` goes as a comment does. */
static int tag_name(const char *s, size_t n, char *out, size_t cap, int *closing) {
    size_t i = 1, k = 0;
    *closing = 0;
    if (n < 3 || s[0] != '<') return 0;
    if (s[1] == '/') { *closing = 1; i = 2; }
    while (i < n && k + 1 < cap && ((s[i] >= 'a' && s[i] <= 'z') || (s[i] >= 'A' && s[i] <= 'Z') || (s[i] >= '0' && s[i] <= '9'))) { char ch = s[i++]; out[k++] = (char)(ch >= 'A' && ch <= 'Z' ? ch + 32 : ch); }
    out[k] = 0;
    return k > 0;
}
static void html_style(Ctx *c, const char *name, size_t from, size_t to) {
    if (!strcmp(name, "b") || !strcmp(name, "strong")) put(c, from, to, -1, -1, LF_BOLD);
    else if (!strcmp(name, "i") || !strcmp(name, "em") || !strcmp(name, "cite")) put(c, from, to, -1, -1, LF_ITALIC);
    else if (!strcmp(name, "u") || !strcmp(name, "ins")) put(c, from, to, -1, -1, LF_UNDERLINE);
    else if (!strcmp(name, "s") || !strcmp(name, "del") || !strcmp(name, "strike")) put(c, from, to, -1, -1, LF_STRIKE);
    else if (!strcmp(name, "mark")) put(c, from, to, -1, EX_COLOR_HIGHLIGHT, 0);
    else if (!strcmp(name, "code") || !strcmp(name, "kbd") || !strcmp(name, "samp")) put(c, from, to, EX_COLOR_CODE_TEXT, EX_COLOR_CODE_BACKGROUND, LF_MONO);
    else if (!strcmp(name, "sub") || !strcmp(name, "sup") || !strcmp(name, "small")) scale(c, from, to, SCALE_SMALL);
}
static void html_tag(Ctx *c, size_t a, size_t e) {
    const char *line = c->env->line;
    char name[16], other[16];
    int closing, oc;
    size_t k;
    if (a < c->ls || e > c->le) return;
    if (e - a >= 4 && !memcmp(line + (a - c->ls), "<!--", 4)) { if (!touched(c, a, e)) hide(c, a, e, 1); return; }
    if (!tag_name(line + (a - c->ls), e - a, name, sizeof name, &closing)) return;
    if (!closing) {   /* the element's end on this line: </name> at the same depth */
        int depth = 0;
        for (k = e; k + 2 < c->le; k++) {
            size_t q;
            if (line[k - c->ls] != '<') continue;
            for (q = k; q < c->le && line[q - c->ls] != '>'; q++) {}
            if (q >= c->le) break;
            if (!tag_name(line + (k - c->ls), q + 1 - k, other, sizeof other, &oc) || strcmp(other, name)) continue;
            if (!oc && line[q - 1 - c->ls] != '/') depth++;
            else if (oc && depth-- == 0) {
                if (!touched(c, a, q + 1)) { hide(c, a, e, 1); hide(c, k, q + 1, 1); html_style(c, name, e, k); }
                return;
            }
        }
    } else {          /* a closing tag: its element starts earlier on the line */
        int depth = 0;
        for (k = a; k-- > c->ls; ) {
            size_t q;
            if (line[k - c->ls] != '<') continue;
            for (q = k; q < a && line[q - c->ls] != '>'; q++) {}
            if (q >= a || !tag_name(line + (k - c->ls), q + 1 - k, other, sizeof other, &oc) || strcmp(other, name)) continue;
            if (oc) depth++;
            else if (depth-- == 0) { if (!touched(c, k, e)) hide(c, a, e, 1); return; }
        }
    }
    if (!touched(c, a, e)) hide(c, a, e, 1);                                       /* a tag on its own (<br>, an unknown one, one not closed on the line) */
}

static int callout_token(unsigned level) { return (int)(EX_COLOR_CALLOUT_NOTE + (level < EX_CALLOUT_COUNT ? level : 0)); }

static int apply(const ExMdSpan *sp, void *user) {
    Ctx *c = user;
    size_t a = sp->start, e = sp->end, i;
    int live = c->env->live;
    if (e <= c->ls && !(e == a && a == c->ls)) return 0;
    if (a > c->le) return 1;
    switch (sp->kind) {
    case EX_MD_HEADING:
        put(c, a, e, EX_COLOR_TEXT, -1, LF_BOLD);
        if (live) scale(c, a, e, sp->level >= 1 && sp->level <= 6 ? sp->level : 0);
        break;
    case EX_MD_STRONG: put(c, a, e, -1, -1, LF_BOLD); break;
    case EX_MD_EMPHASIS: put(c, a, e, -1, -1, LF_ITALIC); break;
    case EX_MD_STRIKE: put(c, a, e, -1, -1, LF_STRIKE); break;
    case EX_MD_HIGHLIGHT: put(c, a, e, -1, EX_COLOR_HIGHLIGHT, 0); break;
    case EX_MD_CODE_SPAN: put(c, a, e, EX_COLOR_CODE_TEXT, EX_COLOR_CODE_BACKGROUND, LF_MONO); break;
    case EX_MD_MATH_INLINE:
        put(c, a, e, EX_COLOR_CODE_TEXT, EX_COLOR_CODE_BACKGROUND, LF_MONO);
        if (live && a >= c->ls && e <= c->le && !touched(c, a, e)) {             /* drawn as an equation while no caret is in it (2026-12-10) */
            static int parity;
            parity ^= 1;
            for (i = a; i < e; i++) { B *x = &c->b[i - c->ls]; x->subst = 7; x->bar = (int8_t)parity; x->hide = 0; x->scale = (uint8_t)(sp->level == 1); }
        }
        break;
    case EX_MD_MATH_BLOCK: put(c, a, e, EX_COLOR_CODE_TEXT, -1, LF_MONO); c->line->code = 1; break;
    case EX_MD_FRONTMATTER: put(c, a, e, EX_COLOR_TEXT_MUTED, -1, LF_MONO); break;
    case EX_MD_COMMENT_BLOCK: case EX_MD_COMMENT_INLINE:
        put(c, a, e, EX_COLOR_TEXT_FAINT, -1, 0);
        if (live && !touched(c, a, e)) hide(c, a, e, 1);                          /* a comment is not part of what the note shows (2026-12-10) */
        break;
    case EX_MD_HTML_BLOCK:
        put(c, a, e, EX_COLOR_TEXT_MUTED, -1, LF_MONO);
        if (live && e - a >= 4 && a >= c->ls && !memcmp(c->env->line + (a - c->ls), "<!--", 4) && !touched(c, a, e)) hide(c, a, e, 1);   /* an HTML comment on lines of its own */
        break;
    case EX_MD_HTML_INLINE:
        put(c, a, e, EX_COLOR_TEXT_MUTED, -1, LF_MONO);
        if (live) html_tag(c, a, e);
        break;
    case EX_MD_CODE_BLOCK: c->line->code = 1; break;
    case EX_MD_CODE_BODY: put(c, a, e, EX_COLOR_CODE_TEXT, -1, LF_MONO); break;
    case EX_MD_CODE_INFO: put(c, a, e, EX_COLOR_TEXT_MUTED, -1, 0); break;
    case EX_MD_TAG: put(c, a, e, EX_COLOR_TAG, -1, 0); break;
    case EX_MD_BLOCK_ID: put(c, a, e, EX_COLOR_TEXT_FAINT, -1, 0); break;
    case EX_MD_AUTOLINK: put(c, a, e, EX_COLOR_LINK, -1, LF_UNDERLINE); break;
    case EX_MD_FOOTNOTE_REF: put(c, a, e, EX_COLOR_LINK, -1, 0); if (live) scale(c, a, e, SCALE_SMALL); break;
    case EX_MD_INLINE_FOOTNOTE: put(c, a, e, EX_COLOR_TEXT_MUTED, -1, 0); break;
    case EX_MD_TASK: break;
    case EX_MD_HR: put(c, a, e, EX_COLOR_TEXT_FAINT, -1, 0); break;
    case EX_MD_TABLE_ROW: put(c, a, e, (sp->flags & 2) ? EX_COLOR_TEXT_FAINT : -1, -1, (sp->flags & 1) ? LF_BOLD : 0); break;
    case EX_MD_LINK_TEXT:
        put(c, a, e, EX_COLOR_LINK, -1, LF_UNDERLINE);
        if (live && !touched(c, sp->parent_start, sp->parent_end)) hide(c, a, e, 0);
        break;
    case EX_MD_LINK: case EX_MD_WIKILINK:
        if (live && !touched(c, a, e)) hide(c, a, e, 1);                      /* the parts that are shown are un-hidden below */
        if (sp->kind == EX_MD_WIKILINK) {
            c->alias_end = 0;
            for (i = a > c->ls ? a : c->ls; i < e && i < c->le; i++) {
                size_t k = i - c->ls;
                char ch = c->env->line[k];
                if (ch == '|' || (ch == '\\' && i + 1 < e && c->env->line[k + 1] == '|')) { c->alias_end = e; break; }
            }
        }
        break;
    case EX_MD_LINK_TARGET: case EX_MD_LINK_HEADING: case EX_MD_LINK_BLOCK:
        put(c, a, e, EX_COLOR_LINK, -1, LF_UNDERLINE);
        if (live && c->alias_end == 0 && !touched(c, sp->parent_start, sp->parent_end)) hide(c, a, e, 0);
        break;
    case EX_MD_LINK_ALIAS:
        put(c, a, e, EX_COLOR_LINK, -1, LF_UNDERLINE);
        if (live && !touched(c, sp->parent_start, sp->parent_end)) hide(c, a, e, 0);
        break;
    case EX_MD_LINK_DEST: case EX_MD_LINK_TITLE: put(c, a, e, EX_COLOR_TEXT_MUTED, -1, 0); break;
    case EX_MD_EMBED: case EX_MD_IMAGE: put(c, a, e, EX_COLOR_LINK, -1, 0); break;
    case EX_MD_BLOCKQUOTE: c->in_quote = 1; break;
    case EX_MD_CALLOUT:
        c->line->callout = 1 + (int)sp->level;
        c->in_quote = 1;
        c->callout_level = (int)sp->level;
        break;
    case EX_MD_CALLOUT_TYPE:
        put(c, a, e, callout_token(0), -1, LF_BOLD);                              /* recolored for the real type after the visit */
        if (live && !touched(c, c->ls, c->le)) {                                  /* with a title, the title stands in for [!type] */
            size_t k = e - c->ls + 1;
            while (k < c->len && (c->env->line[k] == '+' || c->env->line[k] == '-' || c->env->line[k] == ' ' || c->env->line[k] == '\t')) k++;
            if (k < c->len) hide(c, a, e, 1);
        }
        break;
    case EX_MD_CALLOUT_TITLE: put(c, a, e, -1, -1, LF_BOLD); break;
    case EX_MD_ESCAPE:
        if (live && !touched(c, a, e)) hide(c, a, a + 1, 1);
        break;
    case EX_MD_HARD_BREAK:
        if (live && !touched(c, a, e)) hide(c, a, e, 1);
        break;
    case EX_MD_LIST_ITEM:
        break;
    case EX_MD_MARKER: {
        ExMdKind pk = sp->parent_kind;
        if (!live) { put(c, a, e, EX_COLOR_TEXT_FAINT, -1, 0); break; }
        if (keeps_syntax(pk)) { put(c, a, e, EX_COLOR_TEXT_FAINT, -1, 0); break; }
        if (c->in_quote && e - a == 1 && c->env->line[a - c->ls] == '>' && pk != EX_MD_BLOCKQUOTE && pk != EX_MD_CALLOUT &&
            (pk == EX_MD_PARAGRAPH || pk == EX_MD_LIST_ITEM || pk == EX_MD_LIST || pk == EX_MD_FOOTNOTE_DEF || pk == EX_MD_HEADING || pk == EX_MD_CODE_BLOCK || pk == EX_MD_CODE_BODY || pk == EX_MD_TABLE_CELL || pk == EX_MD_TABLE || pk == 0)) {
            /* a > of a quote's later line sits inside that line's paragraph (or list or code): it is still the quote's marker */
            if (touched(c, c->ls, c->le)) put(c, a, e, EX_COLOR_TEXT_FAINT, -1, 0);
            else subst(c, a, e, c->callout_level >= 0 ? 6 : 5, c->callout_level >= 0 ? callout_token((unsigned)c->callout_level) : EX_COLOR_BORDER);
            break;
        }
        if (is_active(c, sp)) { put(c, a, e, EX_COLOR_TEXT_FAINT, -1, 0); break; }
        /* the construct is not under the cursor: the syntax goes, or becomes a drawn stand-in */
        switch (pk) {
        case EX_MD_LIST_ITEM:
            if (e - a != 1) put(c, a, e, EX_COLOR_TEXT_MUTED, -1, 0);                      /* an ordered marker stays, quieter */
            else {
                size_t k = a - c->ls;
                char ch = c->env->line[k];
                if (ch == '-' || ch == '*' || ch == '+') {
                    int task = k + 4 < c->len && c->env->line[k + 1] == ' ' && c->env->line[k + 2] == '[' && c->env->line[k + 4] == ']';
                    if (task) hide(c, a, e + 1, 1); else subst(c, a, e, 1, -1);   /* a task shows its box, not a bullet too */
                } else put(c, a, e, EX_COLOR_TEXT_MUTED, -1, 0);
            }
            break;
        case EX_MD_TASK: subst(c, a, e, 3, -1); break;
        case EX_MD_BLOCKQUOTE: subst(c, a, e, 5, EX_COLOR_ACCENT); break;
        case EX_MD_CALLOUT: {
            if (e - a == 1 && c->env->line[a - c->ls] == '>') subst(c, a, e, 6, callout_token(c->callout_level >= 0 ? (unsigned)c->callout_level : 0));
            else {
                char last = c->env->line[e - 1 - c->ls];
                size_t k = e;
                hide(c, a, e, 1);
                if (last == ']' || last == '+' || last == '-') {                      /* the space before the title goes with it */
                    while (k < c->le && (c->env->line[k - c->ls] == ' ' || c->env->line[k - c->ls] == '\t')) k++;
                    hide(c, e, k, 1);
                }
            }
            break;
        }
        case EX_MD_WIKILINK:
            if (e - a == 1 && c->env->line[a - c->ls] == '#' && c->alias_end == 0) subst(c, a, e, 2, -1);
            else hide(c, a, e, 1);
            break;
        case EX_MD_HR: hide(c, a, e, 1); c->line->rule = 1; break;
        default: hide(c, a, e, 1); break;
        }
        break;
    }
    default: break;
    }
    return 0;
}

/* The checkbox state and the callout color need the parent: fix them up after the visit. */
typedef struct Fix { Ctx *c; } Fix;

static int fix_cb(const ExMdSpan *sp, void *user) {
    Ctx *c = ((Fix *)user)->c;
    size_t a = sp->start, e = sp->end, i;
    if (e <= c->ls || a >= c->le + 1) return 0;
    if (sp->kind == EX_MD_TASK && c->env->live && !touched(c, c->ls, c->le)) {
        for (i = a; i < e && i < c->le; i++) if (i >= c->ls && c->b[i - c->ls].subst == 3) c->b[i - c->ls].subst = (uint8_t)(sp->flags == 1 ? 4 : 3);
    }
    if (sp->kind == EX_MD_CALLOUT) {
        for (i = a; i < e && i < c->le; i++) {
            if (i < c->ls) continue;
            if (c->b[i - c->ls].subst == 6) c->b[i - c->ls].bar = (int8_t)callout_token(sp->level);
            if (c->b[i - c->ls].f & LF_BOLD && c->b[i - c->ls].fg == EX_COLOR_CALLOUT_NOTE) c->b[i - c->ls].fg = (int8_t)callout_token(sp->level);
        }
        c->line->callout = 1 + (int)sp->level;
    }
    return 0;
}

/* ---- runs ---- */

/* The font of a run: the text font, or the monospace one for code, in the style of the run (W7: the families come from the settings and the theme). */
static ExFont *pick_font(ExRenderer *r, unsigned f) {
    int mono = (f & LF_MONO) != 0, bold = (f & LF_BOLD) != 0, italic = (f & LF_ITALIC) != 0;
    return ex_font_role(ex_renderer_fonts(r), mono ? EX_FONT_ROLE_MONO : EX_FONT_ROLE_TEXT, bold, italic);
}

static int same(const B *x, const B *y) { return memcmp(x, y, sizeof *x) == 0; }

static int add_run(LLine *l, size_t *cap, const LRun *r) {
    if (l->n == *cap) {
        size_t nc = *cap ? *cap * 2 : 16;
        LRun *nr = realloc(l->runs, nc * sizeof *nr);
        if (!nr) return -1;
        l->runs = nr;
        *cap = nc;
    }
    l->runs[l->n++] = *r;
    return 0;
}

LLine *ll_build(const LEnv *env) {
    LLine *l = calloc(1, sizeof *l);
    Ctx c;
    size_t len = env->le - env->ls, i, cap = 0, x_cur_i;
    float x = 0;
    if (!l) return NULL;
    memset(&c, 0, sizeof c);
    c.env = env; c.ls = env->ls; c.le = env->le; c.len = len; c.line = l;
    c.nsel = env->doc ? ex_doc_sel_count(env->doc) : 0;
    c.callout_level = -1;
    c.tq = calloc(1, sizeof *c.tq);
    c.b = calloc(len + 1, sizeof *c.b);
    l->text = malloc(len + 1);
    if (!c.b || !l->text || !c.tq) { free(c.b); free(l->text); free(l); free(c.tq); return NULL; }
    memcpy(l->text, env->line, len);
    l->text[len] = 0;
    for (i = 0; i < len; i++) { c.b[i].fg = -1; c.b[i].bg = -1; }
    if (env->md) {
        Fix fx;
        ex_md_visit(env->md, env->ls, env->le, apply, &c);
        fx.c = &c;
        ex_md_visit(env->md, env->ls, env->le, fix_cb, &fx);
    }
    /* group the bytes into runs */
    x_cur_i = 0;
    while (x_cur_i < len) {
        size_t j = x_cur_i + 1;
        LRun r;
        const B *b = &c.b[x_cur_i];
        if (b->subst == 7) while (j < len && c.b[j].subst == 7 && c.b[j].bar == b->bar) j++;   /* an equation is one run, whatever styles its bytes have */
        else while (j < len && same(&c.b[j], b)) j++;
        memset(&r, 0, sizeof r);
        r.s = env->ls + x_cur_i; r.e = env->ls + j;
        r.size = env->size * k_scale[b->scale];
        r.fg = b->fg >= 0 ? b->fg : EX_COLOR_TEXT;
        r.bg = b->bg;
        r.flags = b->f;
        r.font = pick_font(env->r, b->f);
        if (b->hide) { r.kind = LRUN_HIDDEN; r.w = 0; }
        else if (b->subst == 1) { r.kind = LRUN_SUBST; r.text = "\xE2\x80\xA2"; r.tlen = 3; r.fg = EX_COLOR_TEXT_MUTED; }
        else if (b->subst == 2) { r.kind = LRUN_SUBST; r.text = " > "; r.tlen = 3; r.fg = EX_COLOR_TEXT_MUTED; }
        else if (b->subst == 3 || b->subst == 4) { r.kind = LRUN_CHECKBOX; r.checked = b->subst == 4; r.fg = EX_COLOR_ACCENT; r.w = env->size * 1.4f * ex_renderer_scale(env->r); }
        else if (b->subst == 7) {
            size_t d = b->scale ? 2 : 1, n0 = j - x_cur_i;
            ExFont *mf = ex_font_builtin(ex_renderer_fonts(env->r), EX_FONT_MATH);
            r.math = mf && n0 > 2 * d ? ex_math_layout(mf, l->text + x_cur_i + d, n0 - 2 * d, 0) : NULL;
            if (r.math && !ex_math_error(r.math)) {
                r.kind = LRUN_MATH; r.size = env->size; r.fg = EX_COLOR_TEXT; r.bg = -1;
                r.w = ex_math_width(r.math) * env->size * ex_renderer_scale(env->r) + env->size * 0.1f * ex_renderer_scale(env->r);
            } else {   /* an equation that cannot be laid out shows its source, as reading mode does */
                if (r.math) { ex_math_free(r.math); r.math = NULL; }
                r.kind = LRUN_TEXT; r.text = l->text + x_cur_i; r.tlen = n0; r.fg = EX_COLOR_ERROR; r.flags = LF_MONO; r.font = pick_font(env->r, LF_MONO); r.size = env->size;
            }
        }
        else if (b->subst == 5 || b->subst == 6) { r.kind = LRUN_BAR; r.fg = b->bar >= 0 ? b->bar : EX_COLOR_BORDER; r.w = env->size * 0.9f * ex_renderer_scale(env->r); l->quote_depth++; }
        else { r.kind = LRUN_TEXT; r.text = l->text + x_cur_i; r.tlen = j - x_cur_i; }
        if (r.kind == LRUN_TEXT || r.kind == LRUN_SUBST) {
            if (ex_shape(ex_renderer_fonts(env->r), r.font, ex_px(env->r, r.size), r.text, r.tlen, &r.sh) >= 0) { r.shaped = 1; r.w = r.sh.width; }
            else { memset(&r.sh, 0, sizeof r.sh); r.w = 0; }
        }
        r.x = x;
        x += r.w;
        if (add_run(l, &cap, &r) != 0) break;
        x_cur_i = j;
    }
    l->width = x;
    free(c.b);
    l->touch = c.tq->v; l->ntouch = c.tq->n; l->touch_ok = !c.tq->oom;
    free(c.tq);
    {
        static unsigned long next_id;      /* the interface thread builds every layout */
        size_t k;
        l->id = ++next_id;
        l->ordered = 1;
        for (k = 1; k < l->n && l->ordered; k++)
            if (l->runs[k].e < l->runs[k - 1].e || l->runs[k].x + l->runs[k].w < l->runs[k - 1].x + l->runs[k - 1].w) l->ordered = 0;
    }
    return l;
}

void ll_free(LLine *l) {
    size_t i;
    if (!l) return;
    for (i = 0; i < l->n; i++) { if (l->runs[i].shaped) ex_shaped_free(&l->runs[i].sh); if (l->runs[i].math) ex_math_free(l->runs[i].math); }
    free(l->runs);
    free(l->text);
    free(l->touch);
    free(l);
}

float ll_x_of(const LLine *l, size_t off) {
    size_t i = 0;
    float x = 0;
    if (l->ordered && l->n > 8) {   /* the first run that ends after off; the ones before it only set x to their right edge */
        size_t lo = 0, hi = l->n;
        while (lo < hi) { size_t mid = lo + (hi - lo) / 2; if (off >= l->runs[mid].e) lo = mid + 1; else hi = mid; }
        if (lo > 0) x = l->runs[lo - 1].x + l->runs[lo - 1].w;
        i = lo;
    }
    for (; i < l->n; i++) {
        const LRun *r = &l->runs[i];
        if (off >= r->e) { x = r->x + r->w; continue; }
        if (off <= r->s) return r->x;
        if (r->kind == LRUN_TEXT && r->shaped) return r->x + ex_shaped_x_for_offset(&r->sh, off - r->s, r->tlen);
        return (off - r->s) * 2 < (r->e - r->s) ? r->x : r->x + r->w;        /* inside a stand-in: its nearer edge */
    }
    return x;
}

size_t ll_offset_at(const LLine *l, float x, size_t ls, size_t le) {
    size_t i = 0;
    if (l->ordered && l->n > 8) {   /* the runs before the first whose right edge is past x cannot be chosen (the last one is chosen only when no other is) */
        size_t lo = 0, hi = l->n;
        while (lo < hi) { size_t mid = lo + (hi - lo) / 2; if (x < l->runs[mid].x + l->runs[mid].w) hi = mid; else lo = mid + 1; }
        i = lo < l->n ? lo : l->n - 1;
    }
    for (; i < l->n; i++) {
        const LRun *r = &l->runs[i];
        if (r->w <= 0 && r->kind == LRUN_HIDDEN) continue;
        if (x < r->x + r->w || i + 1 == l->n) {
            if (r->kind == LRUN_TEXT && r->shaped) {
                size_t off = ex_shaped_offset_for_x(&r->sh, x - r->x, r->tlen);
                return r->s + off;
            }
            return x - r->x < r->w / 2 ? r->s : r->e;
        }
    }
    (void)ls;
    return le;
}

size_t ll_display(const LLine *l, char *out, size_t cap) {
    size_t i, n = 0;
    for (i = 0; i < l->n; i++) {
        const LRun *r = &l->runs[i];
        const char *t = NULL;
        size_t tl = 0;
        if (r->kind == LRUN_TEXT || r->kind == LRUN_SUBST) { t = r->text; tl = r->tlen; }
        else if (r->kind == LRUN_CHECKBOX) { t = r->checked ? "\xE2\x98\x91" : "\xE2\x98\x90"; tl = 3; }
        else if (r->kind == LRUN_BAR) { t = "\xE2\x94\x82"; tl = 3; }
        else if (r->kind == LRUN_MATH) { t = "\xE2\x9F\xA8math\xE2\x9F\xA9"; tl = 10; }   /* ⟨math⟩ */
        if (t && n + tl < cap) { memcpy(out + n, t, tl); n += tl; }
    }
    if (cap) out[n < cap ? n : cap - 1] = 0;
    return n;
}
