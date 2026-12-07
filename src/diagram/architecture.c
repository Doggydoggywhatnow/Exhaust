/* Mermaid architecture diagrams (2026-12-07): `architecture-beta` (or `architecture`), `group id(icon)[Title]`, `service id(icon)[Title]` and
 * `junction id`, each optionally `in group`; links `a:R -- L:b`, `a:R --> L:b`, `a:R <-- L:b`, `a:R <--> L:b`, with a label as `a:R -[text]- L:b`,
 * and from a group's edge as `a{group}:R -- L:b`; `align row a b c` and `align column a b`. The sides of a link say where its far end lies (R and L:
 * to the right; B and T: below), so services are put on a grid by following the links outwards from the first, and an aligned row or column is
 * made straight. The icons cloud, database, disk, internet and server are drawn as shapes; any other icon (`logos:...`) as a rounded box. A group is
 * a frame around its services with its title; a link runs at right angles from the side it names to the other's side. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "diagram_internal.h"

#define AR_MAX 300
#define CELLW 11.0f
#define CELLH 9.0f
#define ICON 4.0f

enum { A_SERVICE, A_JUNCTION, A_GROUP };
typedef struct ANode { char *id, *icon, *title; int kind, group, gx, gy, placed; float x, y, w, h, below; } ANode;   /* below: the title's height under the icon */   /* x, y, w, h: the icon (or a group's frame) */
typedef struct AEdge { int a, b, ga, gb; char sa, sb; int hs, he; char *label; } AEdge;                 /* ga, gb: from the group's frame */
typedef struct AC { ExDiagram *d; ANode *n; int nn; AEdge *e; int ne, cape; char **align; int nalign; } AC;

static int is_id_char(unsigned char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || c == '-' || c >= 0x80; }
static int kw(const char *s, size_t n, const char *w) { size_t l = strlen(w); return n >= l && !strncmp(s, w, l) && (n == l || s[l] == ' ' || s[l] == '\t'); }
static void skip_ws(const char *s, size_t n, size_t *p) { while (*p < n && (s[*p] == ' ' || s[*p] == '\t')) (*p)++; }

static int find(const AC *c, const char *id, size_t n) {
    int i;
    for (i = 0; i < c->nn; i++) if (strlen(c->n[i].id) == n && !memcmp(c->n[i].id, id, n)) return i;
    return -1;
}

static int word(const char *s, size_t n, size_t *p, size_t *st) {   /* an id at *p; its start in *st; 0 when none */
    skip_ws(s, n, p);
    *st = *p;
    while (*p < n && is_id_char((unsigned char)s[*p]) && !(s[*p] == '-' && *p + 1 < n && (s[*p + 1] == '-' || s[*p + 1] == '>' || s[*p + 1] == '['))) (*p)++;
    return *p > *st;
}

static void declare(AC *c, const char *s, size_t n, int kind, size_t p) {
    size_t st;
    ANode *t, *nd;
    if (!word(s, n, &p, &st)) { dg_fail(c->d, "a name was expected: %.*s", (int)(n > 30 ? 30 : n), s); return; }
    if (find(c, s + st, p - st) >= 0) { dg_fail(c->d, "%.*s is defined twice", (int)(p - st), s + st); return; }
    if (c->nn >= AR_MAX) { dg_fail(c->d, "more than %d services, junctions and groups", AR_MAX); return; }
    t = realloc(c->n, (size_t)(c->nn + 1) * sizeof *t);
    if (!t) { dg_fail(c->d, "out of memory"); return; }
    c->n = t;
    nd = &c->n[c->nn];
    memset(nd, 0, sizeof *nd);
    nd->kind = kind; nd->group = -1;
    nd->id = dg_strndup(s + st, p - st);
    c->nn++;
    if (kind != A_JUNCTION && p < n && s[p] == '(') {
        size_t e = p + 1;
        while (e < n && s[e] != ')') e++;
        if (e >= n) { dg_fail(c->d, "an icon is not closed with )"); return; }
        nd->icon = dg_strndup(s + p + 1, e - p - 1);
        p = e + 1;
    }
    if (kind != A_JUNCTION && p < n && s[p] == '[') {
        size_t e = p + 1;
        while (e < n && s[e] != ']') e++;
        if (e >= n) { dg_fail(c->d, "a title is not closed with ]"); return; }
        nd->title = dg_clean_label(s + p + 1, e - p - 1);
        p = e + 1;
    }
    skip_ws(s, n, &p);
    if (n - p >= 2 && !strncmp(s + p, "in", 2) && (n - p == 2 || s[p + 2] == ' ')) {
        int g;
        p += 2;
        if (!word(s, n, &p, &st)) { dg_fail(c->d, "a group was expected after in"); return; }
        g = find(c, s + st, p - st);
        if (g < 0 || c->n[g].kind != A_GROUP) { dg_fail(c->d, "no group %.*s", (int)(p - st), s + st); return; }
        c->n[c->nn - 1].group = g;
        skip_ws(s, n, &p);
    }
    if (p < n) dg_fail(c->d, "unexpected text: %.*s", (int)(n - p > 20 ? 20 : n - p), s + p);
}

static int side(char ch) { return ch == 'L' || ch == 'R' || ch == 'T' || ch == 'B'; }

/* one end of a link: `id`, `id{group}`, then (on the left) `:S` or (on the right) the side before it */
static int end_ref(AC *c, const char *s, size_t n, size_t *p, int *grp) {
    size_t st;
    int k;
    if (!word(s, n, p, &st)) return -2;
    k = find(c, s + st, *p - st);
    if (k < 0) { dg_fail(c->d, "no service or junction %.*s", (int)(*p - st), s + st); return -1; }
    *grp = 0;
    if (n - *p >= 7 && !strncmp(s + *p, "{group}", 7)) {
        *p += 7; *grp = 1;
        if (c->n[k].group < 0) { dg_fail(c->d, "%s is in no group", c->n[k].id); return -1; }
    }
    return k;
}

static void link(AC *c, const char *s, size_t n) {
    size_t p = 0;
    AEdge e;
    memset(&e, 0, sizeof e);
    if ((e.a = end_ref(c, s, n, &p, &e.ga)) < 0) { if (e.a == -2) dg_fail(c->d, "unknown line: %.*s", (int)(n > 30 ? 30 : n), s); return; }
    if (p + 1 >= n || s[p] != ':' || !side(s[p + 1])) { dg_fail(c->d, "a side (:L :R :T :B) was expected after %s", c->n[e.a].id); return; }
    e.sa = s[p + 1]; p += 2;
    skip_ws(s, n, &p);
    if (p < n && s[p] == '<') { e.hs = EXD_H_ARROW; p++; }
    if (p >= n || s[p] != '-') { dg_fail(c->d, "a link -- was expected"); return; }
    p++;
    if (p < n && s[p] == '[') {   /* -[label]- */
        size_t q = p + 1;
        while (q < n && s[q] != ']') q++;
        if (q >= n) { dg_fail(c->d, "a link label is not closed with ]"); return; }
        e.label = dg_clean_label(s + p + 1, q - p - 1);
        p = q + 1;
    }
    if (p >= n || s[p] != '-') { free(e.label); dg_fail(c->d, "a link -- was expected"); return; }
    p++;
    if (p < n && s[p] == '>') { e.he = EXD_H_ARROW; p++; }
    skip_ws(s, n, &p);
    if (p + 1 >= n || !side(s[p]) || s[p + 1] != ':') { free(e.label); dg_fail(c->d, "a side (L: R: T: B:) was expected before the second end"); return; }
    e.sb = s[p]; p += 2;
    if ((e.b = end_ref(c, s, n, &p, &e.gb)) < 0) { free(e.label); if (e.b == -2) dg_fail(c->d, "a service was expected after the side"); return; }
    skip_ws(s, n, &p);
    if (p < n) { free(e.label); dg_fail(c->d, "unexpected text after the link: %.*s", (int)(n - p > 20 ? 20 : n - p), s + p); return; }
    if (c->ne >= AR_MAX * 4) { free(e.label); dg_fail(c->d, "too many links"); return; }
    if (c->ne == c->cape) { int nc = c->cape ? c->cape * 2 : 8; AEdge *t = realloc(c->e, (size_t)nc * sizeof *t); if (!t) { free(e.label); dg_fail(c->d, "out of memory"); return; } c->e = t; c->cape = nc; }
    c->e[c->ne++] = e;
}

static void statement(AC *c, const char *s, size_t n) {
    while (n && (s[n - 1] == ' ' || s[n - 1] == '\t' || s[n - 1] == ';')) n--;
    if (!n) return;
    if (kw(s, n, "group")) { declare(c, s, n, A_GROUP, 5); return; }
    if (kw(s, n, "service")) { declare(c, s, n, A_SERVICE, 7); return; }
    if (kw(s, n, "junction")) { declare(c, s, n, A_JUNCTION, 8); return; }
    if (kw(s, n, "align")) {   /* kept as text and applied after the grid is made */
        char **t = realloc(c->align, (size_t)(c->nalign + 1) * sizeof *t);
        if (!t) { dg_fail(c->d, "out of memory"); return; }
        c->align = t;
        c->align[c->nalign] = dg_strndup(s + 5, n - 5);
        if (c->align[c->nalign]) c->nalign++;
        return;
    }
    if (kw(s, n, "title") || kw(s, n, "accTitle") || kw(s, n, "accDescr")) return;
    link(c, s, n);
}

static int occupied(const AC *c, int x, int y, int except) {
    int i;
    for (i = 0; i < c->nn; i++) if (i != except && c->n[i].kind != A_GROUP && c->n[i].placed && c->n[i].gx == x && c->n[i].gy == y) return 1;
    return 0;
}

/* the first free cell from (x, y) going across the step (dx, dy): at the cell, then 1, -1, 2, -2 ... to the side */
static void free_cell(const AC *c, int self, int *x, int *y, int dx, int dy) {
    int k;
    for (k = 0; k < 2 * AR_MAX; k++) {
        int off = k, tx = *x + (dx ? 0 : off), ty = *y + (dx ? off : 0);   /* onwards only: siblings keep the order they were written in */
        if (!dx && !dy) { tx = *x + k; ty = *y; }
        if (!occupied(c, tx, ty, self)) { *x = tx; *y = ty; return; }
    }
}

static void step_of(const AEdge *e, int *dx, int *dy) {   /* where b lies from a, by the sides */
    int x = (e->sa == 'R') - (e->sa == 'L') + (e->sb == 'L') - (e->sb == 'R');
    int y = (e->sa == 'B') - (e->sa == 'T') + (e->sb == 'T') - (e->sb == 'B');
    *dx = x > 0 ? 1 : x < 0 ? -1 : 0;
    *dy = y > 0 ? 1 : y < 0 ? -1 : 0;
    if (!*dx && !*dy) *dx = 1;
}

static void grid(AC *c) {
    int i, k, changed = 1, nextx = 0;
    for (;;) {
        int start = -1;
        for (i = 0; i < c->nn; i++) if (c->n[i].kind != A_GROUP && !c->n[i].placed) { start = i; break; }
        if (start < 0) break;
        {   /* a new part of the graph goes to the right of everything placed so far */
            int mx = -1;
            for (i = 0; i < c->nn; i++) if (c->n[i].placed && c->n[i].kind != A_GROUP && c->n[i].gx > mx) mx = c->n[i].gx;
            nextx = mx + 1;
            c->n[start].gx = nextx; c->n[start].gy = 0;
            free_cell(c, start, &c->n[start].gx, &c->n[start].gy, 0, 0);
            c->n[start].placed = 1;
        }
        for (changed = 1; changed; ) {
            changed = 0;
            for (k = 0; k < c->ne; k++) {
                AEdge *e = &c->e[k];
                int dx, dy, from, to, x, y;
                if (c->n[e->a].placed == c->n[e->b].placed) continue;
                step_of(e, &dx, &dy);
                if (c->n[e->a].placed) { from = e->a; to = e->b; } else { from = e->b; to = e->a; dx = -dx; dy = -dy; }
                x = c->n[from].gx + dx; y = c->n[from].gy + dy;
                free_cell(c, to, &x, &y, dx, dy);
                c->n[to].gx = x; c->n[to].gy = y; c->n[to].placed = 1;
                changed = 1;
            }
        }
    }
    for (i = 0; i < c->nalign; i++) {   /* align row a b c: the y of the first; align column: its x */
        const char *s = c->align[i];
        size_t n = strlen(s), p = 0, st;
        int row, first = -1;
        skip_ws(s, n, &p);
        if (kw(s + p, n - p, "row")) { row = 1; p += 3; }
        else if (kw(s + p, n - p, "column")) { row = 0; p += 6; }
        else { dg_fail(c->d, "align row or align column was expected"); return; }
        while (word(s, n, &p, &st)) {
            int j = find(c, s + st, p - st);
            if (j < 0 || c->n[j].kind == A_GROUP) { dg_fail(c->d, "no service %.*s to align", (int)(p - st), s + st); return; }
            if (first < 0) { first = j; continue; }
            if (row && c->n[j].gy != c->n[first].gy) { int x = c->n[j].gx, y = c->n[first].gy; free_cell(c, j, &x, &y, 0, 1); c->n[j].gx = x; c->n[j].gy = y; }
            if (!row && c->n[j].gx != c->n[first].gx) { int x = c->n[first].gx, y = c->n[j].gy; free_cell(c, j, &x, &y, 1, 0); c->n[j].gx = x; c->n[j].gy = y; }
        }
    }
}

static void side_point(const ANode *nd, char s, float *x, float *y, float *ox, float *oy) {
    *ox = *oy = 0;
    switch (s) {
    case 'L': *x = nd->x; *y = nd->y + nd->h / 2.0f; *ox = -1; break;
    case 'R': *x = nd->x + nd->w; *y = nd->y + nd->h / 2.0f; *ox = 1; break;
    case 'T': *x = nd->x + nd->w / 2.0f; *y = nd->y; *oy = -1; break;
    default: *x = nd->x + nd->w / 2.0f; *y = nd->y + nd->h + nd->below; *oy = 1; break;   /* under the title */
    }
}

int dg_architecture(ExDiagram *d, DgLines *L) {
    AC c;
    const char *line;
    size_t ln;
    int i, k, minx = 0, miny = 0;
    memset(&c, 0, sizeof c);
    c.d = d;
    while (!d->has_err && dg_next_line(L, &line, &ln)) statement(&c, line, ln);
    if (d->has_err) goto done;
    for (i = 0; i < c.nn; i++) if (c.n[i].kind != A_GROUP) break;
    if (i == c.nn) { if (c.nn == 0) { d->w = d->h = 2.0f; goto done; } dg_fail(d, "an architecture diagram needs a service or a junction"); goto done; }
    grid(&c);
    if (d->has_err) goto done;
    for (i = 0; i < c.nn; i++) if (c.n[i].kind != A_GROUP) { if (c.n[i].gx < minx) minx = c.n[i].gx; if (c.n[i].gy < miny) miny = c.n[i].gy; }
    {
        int groups = 0;
        float cw = CELLW, ch = CELLH;
        for (i = 0; i < c.nn; i++) if (c.n[i].kind == A_GROUP) groups++;
        if (groups) { cw += 3.0f; ch += 5.0f; }   /* room for the frames between the cells */
    for (i = 0; i < c.nn; i++) {   /* the icons in their cells */
        ANode *nd = &c.n[i];
        float cx, cy;
        if (nd->kind == A_GROUP) continue;
        cx = (float)(nd->gx - minx) * cw; cy = (float)(nd->gy - miny) * ch;
        if (nd->kind == A_JUNCTION) { nd->w = nd->h = 0.6f; }
        else {
            const char *t = nd->title ? nd->title : nd->id;
            char *wr = dg_wrap(d, t, 0.9f, 9.0f);
            float th = 1.2f;
            if (wr) { dg_text_size(d, wr, strlen(wr), 0.9f, NULL, &th); free(wr); }
            nd->below = th + 0.5f;
            nd->w = nd->h = ICON;
            if (nd->icon && !strcmp(nd->icon, "cloud")) { nd->w = ICON * 1.4f; nd->h = ICON * 0.85f; }
        }
        nd->x = cx - nd->w / 2.0f; nd->y = cy - nd->h / 2.0f;
    }
    }
    for (k = 0; k < c.nn; k++) {   /* the groups, innermost first: a frame around what they hold */
        for (i = c.nn - 1; i >= 0; i--) {
            ANode *g = &c.n[i];
            float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
            int j, any = 0;
            if (g->kind != A_GROUP || g->placed) continue;
            for (j = 0; j < c.nn; j++) {
                const ANode *m = &c.n[j];
                float mx0, my0, mx1, my1;
                if (m->group != i) continue;
                if (m->kind == A_GROUP && !m->placed) { any = -1; break; }   /* an inner group is not framed yet */
                mx0 = m->x; my0 = m->y; mx1 = m->x + m->w; my1 = m->y + m->h;
                if (m->kind == A_SERVICE) { mx0 = m->x + m->w / 2.0f - 4.5f; mx1 = m->x + m->w / 2.0f + 4.5f; my1 += m->below; }   /* its title under it */
                x0 = mx0 < x0 ? mx0 : x0; y0 = my0 < y0 ? my0 : y0;
                x1 = mx1 > x1 ? mx1 : x1; y1 = my1 > y1 ? my1 : y1;
                any = 1;
            }
            if (any < 0) continue;
            if (!any) { x0 = 0; y0 = 0; x1 = 6; y1 = 3; }
            g->x = x0 - 1.0f; g->y = y0 - 3.0f; g->w = x1 - x0 + 2.0f; g->h = y1 - y0 + 4.0f;
            g->placed = 1;
        }
    }
    for (i = 0; i < c.nn; i++) {   /* groups behind, outer first */
        const ANode *g = &c.n[i];
        const char *t = g->title ? g->title : g->id;
        ExDItem *b;
        if (g->kind != A_GROUP) continue;
        b = dg_box(d, EXD_RECT, g->x, g->y, g->w, g->h, EXD_C_NONE, EXD_C_MUTED);
        if (b) b->dash = 1;
        dg_label(d, g->x + 0.8f, g->y + 1.2f, t, strlen(t), 1, 0.95f, EXD_C_TEXT, 1);
    }
    for (k = 0; k < c.ne; k++) {   /* the links: out of the named side, a turn or two at right angles, into the other side */
        const AEdge *e = &c.e[k];
        const ANode *a = e->ga ? &c.n[c.n[e->a].group] : &c.n[e->a], *b = e->gb ? &c.n[c.n[e->b].group] : &c.n[e->b];
        float ax, ay, aox, aoy, bx, by, box, boy, p[16];
        int np = 0;
        side_point(a, e->sa, &ax, &ay, &aox, &aoy);
        side_point(b, e->sb, &bx, &by, &box, &boy);
#define PT(X, Y) do { if (np == 0 || fabsf(p[2 * np - 2] - (X)) > 1e-3f || fabsf(p[2 * np - 1] - (Y)) > 1e-3f) { p[2 * np] = (X); p[2 * np + 1] = (Y); np++; } } while (0)
        PT(ax, ay);
        {
            float sx = ax + aox, sy = ay + aoy, ex = bx + box, ey = by + boy;
            PT(sx, sy);
            if (aox != 0 && box != 0) { float mx = (sx + ex) / 2.0f; PT(mx, sy); PT(mx, ey); }
            else if (aoy != 0 && boy != 0) { float my = (sy + ey) / 2.0f; PT(sx, my); PT(ex, my); }
            else if (aox != 0) PT(ex, sy);
            else PT(sx, ey);
            PT(ex, ey);
        }
        PT(bx, by);
#undef PT
        dg_line(d, p, (size_t)np, EXD_C_LINE, 0, e->hs, e->he);
        if (e->label) dg_edge_label(d, (p[2 * (np / 2 - 1)] + p[2 * (np / 2)]) / 2.0f, (p[2 * (np / 2 - 1) + 1] + p[2 * (np / 2) + 1]) / 2.0f, e->label, 0.85f);
    }
    for (i = 0; i < c.nn; i++) {   /* the icons and their titles */
        const ANode *nd = &c.n[i];
        int shape = EXD_ROUND;
        const char *ic = nd->icon ? nd->icon : "";
        if (nd->kind == A_GROUP) continue;
        if (nd->kind == A_JUNCTION) { dg_box(d, EXD_ELLIPSE, nd->x, nd->y, nd->w, nd->h, EXD_C_LINE, EXD_C_LINE); continue; }
        if (!strcmp(ic, "database")) shape = EXD_CYLINDER;
        else if (!strcmp(ic, "disk")) shape = EXD_DOUBLE_CIRCLE;
        else if (!strcmp(ic, "server")) shape = EXD_SUBROUTINE;
        else if (!strcmp(ic, "internet")) shape = EXD_ELLIPSE;
        else if (!strcmp(ic, "cloud")) shape = EXD_ELLIPSE;
        dg_box(d, shape, nd->x, nd->y, nd->w, nd->h, EXD_C_NODE_FILL, EXD_C_NODE_STROKE);
        if (shape == EXD_ROUND && *ic) {   /* an icon Exhaust has no picture of: its name, small */
            const char *nm = strchr(ic, ':') ? strchr(ic, ':') + 1 : ic;
            char *wr = dg_wrap(d, nm, 0.6f, ICON - 0.4f);
            if (wr) { dg_label(d, nd->x + nd->w / 2.0f, dg_first_line_y(nd->y + nd->h / 2.0f, wr, 0.6f), wr, strlen(wr), 0, 0.6f, EXD_C_MUTED, 0); free(wr); }
        }
        {
            const char *t = nd->title ? nd->title : nd->id;
            char *wr = dg_wrap(d, t, 0.9f, 9.0f);
            if (wr) { dg_label(d, nd->x + nd->w / 2.0f, nd->y + nd->h + 0.9f, wr, strlen(wr), 0, 0.9f, EXD_C_TEXT, 0); free(wr); }
        }
    }
    dg_finalize(d, 0.8f);
done:
    for (i = 0; i < c.nn; i++) { free(c.n[i].id); free(c.n[i].icon); free(c.n[i].title); }
    for (i = 0; i < c.ne; i++) free(c.e[i].label);
    for (i = 0; i < c.nalign; i++) free(c.align[i]);
    free(c.n); free(c.e); free(c.align);
    return d->has_err ? -1 : 0;
}
