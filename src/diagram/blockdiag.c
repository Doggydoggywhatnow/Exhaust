/* Mermaid block diagrams (2026-12-07): `block` or `block-beta`, then blocks placed left to right in a grid of `columns N` (by default one row);
 * `id`, `id["text"]` and every flowchart shape, `id:3` to span three columns, `space` and `space:2` for empty cells, block arrows
 * `id<["text"]>(right)` (left, up, down, x, y), nested `block:id:2 ... end` groups with their own columns, links between blocks (`A --> B`,
 * `A -- "text" --> B`, `---`, `-.->`, `==>`, `A-->|text|B`), `style`, `classDef`, `class` and `:::`. All cells of a group are as wide as its widest
 * cell needs, a row as tall as its tallest; a block fills its cell, a group draws a frame around its cells. Links are straight lines between the
 * blocks' outlines, drawn over the blocks. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "diagram_internal.h"

#define BK_MAX 600

enum { BK_LEAF, BK_SPACE, BK_ARROW, BK_GROUP };
typedef struct BNode {
    char *id, *label, *cls;
    int kind, shape, span, dir, parent, cols;   /* cols: a group's columns, 0 for one row */
    int *kids, nkids, capk;
    DgStyle own;
    float w, h, x, y;                            /* the size it needs; then its place */
} BNode;
typedef struct BEdge { int a, b, dash, hs, he; char *label; } BEdge;
typedef struct BC { ExDiagram *d; BNode *n; int nn; BEdge *e; int ne, cape; int cur; DgClasses cls; int anon; } BC;

static int is_id_char(unsigned char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || c >= 0x80; }

static int find(const BC *c, const char *id, size_t n) {
    int i;
    for (i = 0; i < c->nn; i++) if (c->n[i].id && strlen(c->n[i].id) == n && !memcmp(c->n[i].id, id, n)) return i;
    return -1;
}

static int add_node(BC *c, const char *id, size_t n, int kind) {
    BNode *t;
    if (c->nn >= BK_MAX) { dg_fail(c->d, "more than %d blocks", BK_MAX); return -1; }
    t = realloc(c->n, (size_t)(c->nn + 1) * sizeof *t);
    if (!t) { dg_fail(c->d, "out of memory"); return -1; }
    c->n = t;
    memset(&c->n[c->nn], 0, sizeof c->n[0]);
    c->n[c->nn].id = id ? dg_strndup(id, n) : NULL;
    c->n[c->nn].kind = kind; c->n[c->nn].span = 1; c->n[c->nn].parent = c->cur; c->n[c->nn].shape = EXD_RECT;
    if (c->cur >= 0) {   /* a cell of the current group */
        BNode *g = &c->n[c->cur];
        if (g->nkids == g->capk) { int nc = g->capk ? g->capk * 2 : 8; int *k = realloc(g->kids, (size_t)nc * sizeof *k); if (!k) { dg_fail(c->d, "out of memory"); return -1; } g->kids = k; g->capk = nc; }
        g->kids[g->nkids++] = c->nn;
    }
    return c->nn++;
}

static void skip_ws(const char *s, size_t n, size_t *p) { while (*p < n && (s[*p] == ' ' || s[*p] == '\t')) (*p)++; }

static int read_span(const char *s, size_t n, size_t *p) {   /* `:3` after a block; 1 when there is none */
    int v = 0;
    if (*p + 1 < n && s[*p] == ':' && s[*p + 1] >= '0' && s[*p + 1] <= '9') {
        (*p)++;
        while (*p < n && s[*p] >= '0' && s[*p] <= '9' && v < 1000) { v = v * 10 + (s[*p] - '0'); (*p)++; }
        return v < 1 ? 1 : v;
    }
    return 1;
}

/* a block at *p: id, then a shape, a block arrow, :::class and :span; creates it the first time its id is seen (as a cell of the current group) */
static int parse_block(BC *c, const char *s, size_t n, size_t *pos) {
    size_t p = *pos, st = p;
    int idx, shape, r;
    char *label = NULL;
    while (p < n && (is_id_char((unsigned char)s[p]) || (s[p] == '-' && p + 1 < n && is_id_char((unsigned char)s[p + 1]) && p > st))) p++;
    if (p == st) { dg_fail(c->d, "a block was expected: %.*s", (int)(n - st > 24 ? 24 : n - st), s + st); return -1; }
    idx = find(c, s + st, p - st);
    if (idx < 0 && (idx = add_node(c, s + st, p - st, BK_LEAF)) < 0) return -1;
    if (n - p >= 2 && s[p] == '<' && s[p + 1] == '[') {   /* a block arrow: <["text"]>(dir) */
        size_t q = p + 2, e;
        int inq = 0;
        while (q + 1 < n && !(!inq && s[q] == ']' && s[q + 1] == '>')) { if (s[q] == '"') inq = !inq; q++; }
        if (q + 1 >= n) { dg_fail(c->d, "a block arrow is not closed with ]>"); return -1; }
        free(c->n[idx].label);
        c->n[idx].label = dg_clean_label(s + p + 2, q - p - 2);
        if (c->n[idx].label) {   /* &nbsp; is a space here */
            char *t = c->n[idx].label, *o = t;
            while (*t) { if (!strncmp(t, "&nbsp;", 6)) { *o++ = ' '; t += 6; } else *o++ = *t++; }
            *o = 0;
        }
        c->n[idx].kind = BK_ARROW;
        p = q + 2;
        if (p >= n || s[p] != '(') { dg_fail(c->d, "a block arrow needs a direction: (right)"); return -1; }
        e = p + 1;
        while (e < n && s[e] != ')') e++;
        if (e >= n) { dg_fail(c->d, "the direction of a block arrow is not closed"); return -1; }
        {
            static const char *const dirs[] = { "right", "left", "up", "down", "x", "y" };
            size_t a = p + 1, z;
            int k;
            while (a < e && s[a] == ' ') a++;
            z = a;
            while (z < e && s[z] != ',' && s[z] != ' ') z++;
            c->n[idx].dir = -1;
            for (k = 0; k < 6; k++) if (strlen(dirs[k]) == z - a && !strncmp(s + a, dirs[k], z - a)) c->n[idx].dir = k;
            if (c->n[idx].dir < 0) { dg_fail(c->d, "unknown direction of a block arrow: %.*s", (int)(e - p - 1), s + p + 1); return -1; }
        }
        p = e + 1;
    } else if ((r = dg_shape_at(c->d, s, n, &p, &shape, &label)) < 0) return -1;
    else if (r > 0) { free(c->n[idx].label); c->n[idx].label = label; c->n[idx].shape = shape; }
    if (n - p >= 3 && !strncmp(s + p, ":::", 3)) {
        size_t c0;
        p += 3; c0 = p;
        while (p < n && (is_id_char((unsigned char)s[p]) || s[p] == '-')) p++;
        dg_add_classes(&c->n[idx].cls, s + c0, p - c0);
    }
    {
        size_t q = p;
        int sp = read_span(s, n, &q);
        if (q != p) { c->n[idx].span = sp; p = q; }
    }
    *pos = p;
    return idx;
}

/* a link at *p: --> --- -.-> ==> --x --o, with `-- text -->` or |text|; 0 when none starts here */
static int parse_link(const char *s, size_t n, size_t *pos, int *dash, int *hs, int *he, char **label) {
    size_t p = *pos, q;
    char body = 0;
    *dash = 0; *hs = 0; *he = 0; *label = NULL;
    if (p < n && s[p] == '<') { *hs = EXD_H_ARROW; p++; }
    if (p + 1 < n && s[p] == '-' && s[p + 1] == '.') { *dash = 2; body = '.'; p += 2; while (p < n && s[p] == '.') p++; if (p < n && s[p] == '-') p++; }
    else if (p + 1 < n && s[p] == '=' && s[p + 1] == '=') { body = '='; p += 2; }
    else if (p + 1 < n && s[p] == '-' && s[p + 1] == '-') { body = '-'; p += 2; }
    else return 0;
    if (body != '.' && p < n && s[p] == ' ') {   /* `-- text -->` */
        q = p;
        while (q + 1 < n && !(s[q] == body && s[q + 1] == body)) q++;
        if (q + 1 >= n) return 0;
        *label = dg_clean_label(s + p, q - p);
        p = q;
    }
    while (p < n && s[p] == body) p++;
    if (p < n && s[p] == '>') { *he = EXD_H_ARROW; p++; }
    else if (p < n && (s[p] == 'x' || s[p] == 'o') && (p + 1 >= n || s[p + 1] == ' ' || s[p + 1] == '|')) { *he = s[p] == 'x' ? EXD_H_CROSS : EXD_H_CIRCLE; p++; }
    skip_ws(s, n, &p);
    if (p < n && s[p] == '|') {
        q = p + 1;
        while (q < n && s[q] != '|') q++;
        if (q < n) { free(*label); *label = dg_clean_label(s + p + 1, q - p - 1); p = q + 1; }
    }
    *pos = p;
    return 1;
}

static int kw(const char *s, size_t n, const char *w) { size_t l = strlen(w); return n >= l && !strncmp(s, w, l) && (n == l || s[l] == ' ' || s[l] == '\t' || s[l] == ':'); }

static void statement(BC *c, const char *s, size_t n) {
    size_t p = 0;
    while (n && (s[n - 1] == ' ' || s[n - 1] == '\t' || s[n - 1] == ';')) n--;
    if (!n) return;
    if (kw(s, n, "columns")) {
        size_t q = 7;
        skip_ws(s, n, &q);
        if (n - q == 4 && !strncmp(s + q, "auto", 4)) c->n[c->cur].cols = 0;
        else { int v = atoi(s + q); if (v < 1 || v > 200) { dg_fail(c->d, "columns is a number from 1 to 200 or auto"); return; } c->n[c->cur].cols = v; }
        return;
    }
    if (n == 3 && !strncmp(s, "end", 3)) {
        if (c->n[c->cur].parent < 0) { dg_fail(c->d, "`end` without a block"); return; }
        c->cur = c->n[c->cur].parent;
        return;
    }
    if (kw(s, n, "block")) {   /* block, block:id, block:id:2 */
        int g;
        p = 5;
        if (p < n && s[p] == ':') {
            size_t st = ++p;
            while (p < n && (is_id_char((unsigned char)s[p]) || s[p] == '-')) p++;
            if (p == st) { dg_fail(c->d, "a name was expected after block:"); return; }
            if (find(c, s + st, p - st) >= 0) { dg_fail(c->d, "%.*s is used twice", (int)(p - st), s + st); return; }
            g = add_node(c, s + st, p - st, BK_GROUP);
        } else {
            char name[24];
            snprintf(name, sizeof name, "\x01" "block%d", c->anon++);   /* a name no text can give */
            g = add_node(c, name, strlen(name), BK_GROUP);
        }
        if (g < 0) return;
        c->n[g].span = read_span(s, n, &p);
        skip_ws(s, n, &p);
        if (p < n) { dg_fail(c->d, "unexpected text after block: %.*s", (int)(n - p > 20 ? 20 : n - p), s + p); return; }
        c->cur = g;
        return;
    }
    if (kw(s, n, "classDef")) { dg_classdef(&c->cls, s + 8, n - 8); return; }
    if (kw(s, n, "style") || kw(s, n, "class")) {   /* `style a fill:...`, `class a,b name` */
        int is_class = s[1] == 'l';
        size_t q = 5, e, k;
        skip_ws(s, n, &q);
        e = q;
        while (e < n && s[e] != ' ') e++;
        for (k = q; k < e; ) {
            size_t z = k;
            int idx;
            while (z < e && s[z] != ',') z++;
            if (z > k && (idx = find(c, s + k, z - k)) >= 0) { if (is_class) dg_add_classes(&c->n[idx].cls, s + e, n - e); else dg_style_parse(s + e, n - e, &c->n[idx].own); }
            k = z + 1;
        }
        return;
    }
    if (kw(s, n, "accTitle") || kw(s, n, "accDescr") || kw(s, n, "title")) return;
    while (p < n && !c->d->has_err) {   /* blocks, spaces and links on one line */
        int a, b;
        skip_ws(s, n, &p);
        if (p >= n) break;
        if (n - p >= 5 && !strncmp(s + p, "space", 5) && (p + 5 == n || s[p + 5] == ' ' || s[p + 5] == ':' || s[p + 5] == '\t')) {
            int sp;
            p += 5;
            sp = read_span(s, n, &p);
            if ((a = add_node(c, NULL, 0, BK_SPACE)) < 0) return;
            c->n[a].span = sp;
            continue;
        }
        if ((a = parse_block(c, s, n, &p)) < 0) return;
        for (;;) {   /* a chain of links: a --> b --> c */
            int dash, hs, he;
            char *label;
            size_t q = p;
            skip_ws(s, n, &q);
            if (!parse_link(s, n, &q, &dash, &hs, &he, &label)) break;
            p = q;
            skip_ws(s, n, &p);
            if ((b = parse_block(c, s, n, &p)) < 0) { free(label); return; }
            if (c->ne >= BK_MAX * 4) { free(label); dg_fail(c->d, "too many links"); return; }
            if (c->ne == c->cape) { int nc = c->cape ? c->cape * 2 : 8; BEdge *t = realloc(c->e, (size_t)nc * sizeof *t); if (!t) { free(label); dg_fail(c->d, "out of memory"); return; } c->e = t; c->cape = nc; }
            c->e[c->ne].a = a; c->e[c->ne].b = b; c->e[c->ne].dash = dash; c->e[c->ne].hs = hs; c->e[c->ne].he = he; c->e[c->ne].label = label;
            c->ne++;
            a = b;
        }
    }
}

#define PADG 0.8f   /* between cells and inside a group's frame */

static int ncols(const BNode *g) { return g->cols > 0 ? g->cols : -1; }   /* -1: one row, as many columns as the spans add up to */

/* the size every block needs, inside out (children have higher indices than their group) */
static void measure(BC *c) {
    int i, k;
    for (i = c->nn - 1; i >= 0; i--) {
        BNode *b = &c->n[i];
        const char *lab = b->label ? b->label : (b->id ? b->id : "");
        if (b->kind == BK_SPACE) { b->w = 1.0f; b->h = 2.6f; continue; }
        if (b->kind == BK_ARROW) {
            float tw, th;
            dg_text_size(c->d, lab, strlen(lab), 1.0f, &tw, &th);
            if (b->dir == 2 || b->dir == 3 || b->dir == 5) { b->w = (tw + 0.6f) / 0.6f; b->h = th + (b->dir == 5 ? 4.0f : 3.0f); if (b->w < 3.0f) b->w = 3.0f; }
            else { b->w = tw + 1.2f + (b->dir == 4 ? 3.0f : 1.6f); b->h = th / 0.6f + 0.6f; if (b->h < 3.0f) b->h = 3.0f; }
            continue;
        }
        if (b->kind == BK_LEAF) { dg_shape_size(c->d, b->shape, lab, &b->w, &b->h); if (b->w < 4.0f) b->w = 4.0f; if (b->h < 2.6f) b->h = 2.6f; continue; }
        {   /* a group: the widest cell per column unit, the tallest per row */
            int cols = ncols(b), col = 0, rows = 0, total = 0;
            float unit = 0, rowh = 0, height = 0;
            for (k = 0; k < b->nkids; k++) total += c->n[b->kids[k]].span;
            if (cols < 0) cols = total > 0 ? total : 1;
            for (k = 0; k < b->nkids; k++) {
                const BNode *ch = &c->n[b->kids[k]];
                int sp = ch->span > cols ? cols : ch->span;
                float u = (ch->w - (float)(sp - 1) * PADG) / (float)sp;
                if (u > unit) unit = u;
            }
            for (k = 0; k < b->nkids; k++) {
                const BNode *ch = &c->n[b->kids[k]];
                int sp = ch->span > cols ? cols : ch->span;
                if (col > 0 && col + sp > cols) { height += rowh; rowh = 0; col = 0; rows++; }
                if (ch->h > rowh) rowh = ch->h;
                col += sp;
            }
            if (b->nkids) { height += rowh; rows++; }
            b->cols = cols;
            b->w = (float)cols * unit + (float)(cols - 1) * PADG + 2 * PADG;
            b->h = height + (float)(rows > 0 ? rows - 1 : 0) * PADG + 2 * PADG;
            if (b->nkids == 0) { b->w = 4.0f; b->h = 2.6f; }
        }
    }
}

/* places a group's cells inside the box (x, y, w, h) it was given, outside in */
static void place(BC *c, int gi, float x, float y, float w, float h) {
    BNode *g = &c->n[gi];
    int k, col = 0, row0 = 0, cols = g->cols;
    float unit, cy = y + PADG, rowh = 0;
    g->x = x; g->y = y; g->w = w; g->h = h;
    if (g->kind != BK_GROUP || g->nkids == 0) return;
    unit = (w - 2 * PADG - (float)(cols - 1) * PADG) / (float)cols;
    {   /* the rows' heights, stretched to fill the group */
        float need = 0, extra;
        int rows = 0;
        for (k = 0; k < g->nkids; k++) {
            const BNode *ch = &c->n[g->kids[k]];
            int sp = ch->span > cols ? cols : ch->span;
            if (col > 0 && col + sp > cols) { need += rowh; rowh = 0; col = 0; rows++; }
            if (ch->h > rowh) rowh = ch->h;
            col += sp;
        }
        need += rowh; rows++;
        extra = (h - 2 * PADG - (float)(rows - 1) * PADG - need) / (float)rows;
        if (extra < 0) extra = 0;
        col = 0; rowh = 0;
        for (k = 0; k <= g->nkids; k++) {
            const BNode *ch = k < g->nkids ? &c->n[g->kids[k]] : NULL;
            int sp = ch ? (ch->span > cols ? cols : ch->span) : 0;
            if (!ch || (col > 0 && col + sp > cols)) {   /* the row from row0 to k is done */
                int j, cc = 0;
                for (j = row0; j < k; j++) {
                    BNode *cj = &c->n[g->kids[j]];
                    int spj = cj->span > cols ? cols : cj->span;
                    place(c, g->kids[j], x + PADG + (float)cc * (unit + PADG), cy, (float)spj * unit + (float)(spj - 1) * PADG, rowh + extra);
                    cc += spj;
                }
                cy += rowh + extra + PADG;
                rowh = 0; col = 0; row0 = k;
                if (!ch) break;
            }
            if (ch->h > rowh) rowh = ch->h;
            col += sp;
        }
    }
}

static void clip_to(const BNode *b, float tx, float ty, float *ox, float *oy) {
    int shape = b->kind == BK_LEAF ? b->shape : EXD_RECT;
    dg_clip_box(b->x + b->w / 2.0f, b->y + b->h / 2.0f, b->w, b->h, shape == EXD_ELLIPSE || shape == EXD_DOUBLE_CIRCLE ? EXD_ELLIPSE : shape == EXD_DIAMOND ? EXD_DIAMOND : EXD_RECT, tx, ty, ox, oy);
}

int dg_block(ExDiagram *d, DgLines *L) {
    BC c;
    const char *line;
    size_t ln;
    int i;
    memset(&c, 0, sizeof c);
    c.d = d; c.cur = -1;
    if ((c.cur = add_node(&c, "\x01root", 5, BK_GROUP)) < 0) goto done;
    while (!d->has_err && dg_next_line(L, &line, &ln)) statement(&c, line, ln);
    if (!d->has_err && c.cur != 0) dg_fail(d, "a block is not closed with end");
    if (d->has_err) goto done;
    if (c.n[0].nkids == 0) { d->w = d->h = 2.0f; goto done; }
    measure(&c);
    place(&c, 0, -PADG, -PADG, c.n[0].w, c.n[0].h);
    for (i = 1; i < c.nn; i++) {   /* groups first (they are drawn under their cells: parents come before children), then the blocks */
        BNode *b = &c.n[i];
        size_t b0 = d->n, q;
        DgStyle sty = dg_style_of(&c.cls, b->cls, &b->own);
        const char *lab = b->label ? b->label : b->id;
        if (b->kind == BK_SPACE) continue;
        if (b->kind == BK_GROUP) { dg_box(d, EXD_RECT, b->x, b->y, b->w, b->h, EXD_C_PANEL, EXD_C_NODE_STROKE); }
        else if (b->kind == BK_ARROW) {
            float ax = b->x, ay = b->y, aw = b->w, ah = b->h, nw, nh;   /* as long as the cell, as thick as its label needs */
            ExDItem *a;
            dg_text_size(d, lab ? lab : "", lab ? strlen(lab) : 0, 1.0f, &nw, &nh);
            nh = (b->dir == 2 || b->dir == 3 || b->dir == 5) ? (nw + 0.6f) / 0.6f : nh / 0.6f + 0.6f;   /* the shaft is 60 percent of the thickness */
            if (nh < 3.0f) nh = 3.0f;
            if (b->dir == 2 || b->dir == 3 || b->dir == 5) { if (aw > nh) { ax += (aw - nh) / 2.0f; aw = nh; } }
            else if (ah > nh) { ay += (ah - nh) / 2.0f; ah = nh; }
            a = dg_box(d, EXD_BLOCK_ARROW, ax, ay, aw, ah, EXD_C_NODE_FILL, EXD_C_NODE_STROKE);
            if (a) a->a0 = (float)b->dir;
            if (lab && *lab) dg_label(d, b->x + b->w / 2.0f, dg_first_line_y(b->y + b->h / 2.0f, lab, 1.0f), lab, strlen(lab), 0, 1.0f, EXD_C_TEXT, 0);
        } else {
            float bw = b->w, bh = b->h, bx = b->x, by = b->y;
            if (b->shape == EXD_ELLIPSE || b->shape == EXD_DOUBLE_CIRCLE) { float s = bw < bh ? bw : bh; bx += (bw - s) / 2.0f; by += (bh - s) / 2.0f; bw = bh = s; }
            dg_box(d, b->shape, bx, by, bw, bh, EXD_C_NODE_FILL, EXD_C_NODE_STROKE);
            dg_label(d, b->x + b->w / 2.0f, dg_first_line_y(b->y + b->h / 2.0f, lab, 1.0f), lab, strlen(lab), 0, 1.0f, EXD_C_TEXT, 0);
        }
        if (sty.has && b0 < d->n) {
            dg_style_box(d, &d->items[b0], NULL, &sty);
            for (q = b0 + 1; q < d->n; q++) if (d->items[q].kind == EXD_TEXT) dg_style_box(d, &d->items[b0], &d->items[q], &sty);
        }
    }
    for (i = 0; i < c.ne; i++) {
        const BNode *a = &c.n[c.e[i].a], *b = &c.n[c.e[i].b];
        float p[4];
        if (c.e[i].a == c.e[i].b || a->kind == BK_SPACE || b->kind == BK_SPACE) continue;
        clip_to(a, b->x + b->w / 2.0f, b->y + b->h / 2.0f, &p[0], &p[1]);
        clip_to(b, a->x + a->w / 2.0f, a->y + a->h / 2.0f, &p[2], &p[3]);
        dg_line(d, p, 2, EXD_C_LINE, c.e[i].dash, c.e[i].hs, c.e[i].he);
        if (c.e[i].label) dg_edge_label(d, (p[0] + p[2]) / 2.0f, (p[1] + p[3]) / 2.0f, c.e[i].label, 0.9f);
    }
    dg_finalize(d, 0.8f);
done:
    for (i = 0; i < c.nn; i++) { free(c.n[i].id); free(c.n[i].label); free(c.n[i].cls); free(c.n[i].kids); }
    for (i = 0; i < c.ne; i++) free(c.e[i].label);
    free(c.n); free(c.e);
    dg_classes_free(&c.cls);
    return d->has_err ? -1 : 0;
}
