/* Mermaid C4 diagrams (2026-12-07): `C4Context`, `C4Container`, `C4Component`, `C4Dynamic` and `C4Deployment`. Elements `Person`, `System`, `SystemDb`,
 * `SystemQueue`, `Container`, `ContainerDb`, `ContainerQueue`, `Component`, `ComponentDb`, `ComponentQueue` (each also `_Ext`), boundaries `Boundary`,
 * `Enterprise_Boundary`, `System_Boundary`, `Container_Boundary`, `Deployment_Node`, `Node`, `Node_L`, `Node_R` with `{ ... }`, relationships `Rel`,
 * `BiRel`, `Rel_Back`, `Rel_U`, `Rel_D`, `Rel_L`, `Rel_R` (and `Rel_Up` ...), `RelIndex`; `UpdateElementStyle`, `UpdateRelStyle` and
 * `UpdateLayoutConfig`. Arguments are quoted or plain; named arguments (`$tags="..."`) are read where they mean something and skipped otherwise. The
 * layout is Mermaid's: inside a boundary, its elements in rows of c4ShapeInRow (4), then its boundaries in rows of c4BoundaryInRow (2). An element is
 * a box 13.5 em wide (a cylinder for Db, a stadium for Queue) with its kind in guillemets, its name in bold, its technology in brackets and its
 * description wrapped; a person has a head above. Relationships are straight arrows between the boxes with their label in the middle. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "diagram_internal.h"

#define C4_MAX 400
#define C4_ARGS 8

enum { E_PERSON, E_SYSTEM, E_CONTAINER, E_COMPONENT, E_BOUNDARY, E_NODE };
typedef struct CEl {
    char *id, *label, *techn, *descr, *type;   /* type: a boundary's or node's type text */
    int kind, ext, shape, parent, boundary;    /* shape: EXD_RECT, EXD_CYLINDER or EXD_STADIUM */
    int bg, border, font;                       /* custom roles from UpdateElementStyle, 0 for none */
    float x, y, w, h;
} CEl;
typedef struct CRel { int a, b, both, back; char *label, *techn; int text, line; float ox, oy; } CRel;
typedef struct CC { ExDiagram *d; CEl *e; int ne; CRel *r; int nr, capr; int cur; int shape_row, boundary_row; } CC;

/* the arguments of `Name(a, "b", $k="v")` from the ( at *p: plain or quoted, with their $names (NULL when positional); returns the count, -1 on error */
static int args(ExDiagram *d, const char *s, size_t n, size_t *p, char **val, char **name) {
    size_t i = *p + 1;
    int k = 0;
    for (;;) {
        size_t st, e;
        while (i < n && (s[i] == ' ' || s[i] == '\t')) i++;
        if (i < n && s[i] == ')') { i++; break; }
        if (i >= n) { dg_fail(d, "a ) is missing"); goto bad; }
        if (k >= C4_ARGS) { dg_fail(d, "too many arguments"); goto bad; }
        name[k] = NULL;
        if (s[i] == '$') {   /* $name="value" */
            st = ++i;
            while (i < n && s[i] != '=' && s[i] != ',' && s[i] != ')') i++;
            name[k] = dg_strndup(s + st, i - st);
            if (i < n && s[i] == '=') i++;
        }
        while (i < n && s[i] == ' ') i++;
        if (i < n && s[i] == '"') {
            st = ++i;
            while (i < n && s[i] != '"') i++;
            if (i >= n) { free(name[k]); dg_fail(d, "a quoted argument is not closed"); goto bad; }
            e = i++;
        } else {
            st = i;
            while (i < n && s[i] != ',' && s[i] != ')') i++;
            e = i;
            while (e > st && s[e - 1] == ' ') e--;
        }
        val[k] = dg_clean_label(s + st, e - st);
        k++;
        while (i < n && s[i] == ' ') i++;
        if (i < n && s[i] == ',') { i++; continue; }
        if (i < n && s[i] == ')') { i++; break; }
        dg_fail(d, "a , or ) was expected in the arguments");
        goto bad;
    }
    *p = i;
    return k;
bad:
    while (k-- > 0) { free(val[k]); free(name[k]); }
    return -1;
}

static int find(const CC *c, const char *id) {
    int i;
    for (i = 0; i < c->ne; i++) if (!strcmp(c->e[i].id, id)) return i;
    return -1;
}

static const char *named(char **val, char **name, int n, const char *key) {
    int i;
    for (i = 0; i < n; i++) if (name[i] && !strcmp(name[i], key)) return val[i];
    return NULL;
}

/* the k-th positional argument */
static char *pos_arg(char **val, char **name, int n, int k) {
    int i;
    for (i = 0; i < n; i++) if (!name[i] && k-- == 0) return val[i];
    return NULL;
}

static int color_arg(ExDiagram *d, char **val, char **name, int n, const char *key) {
    const char *v = named(val, name, n, key);
    uint32_t rgba;
    if (!v || !dg_parse_color(v, strlen(v), &rgba)) return 0;
    return dg_color_role(d, rgba);
}

static const struct { const char *name; int kind, ext, shape; } ELEMENTS[] = {
    {"Person", E_PERSON, 0, EXD_RECT}, {"Person_Ext", E_PERSON, 1, EXD_RECT},
    {"System", E_SYSTEM, 0, EXD_RECT}, {"System_Ext", E_SYSTEM, 1, EXD_RECT}, {"SystemDb", E_SYSTEM, 0, EXD_CYLINDER}, {"SystemDb_Ext", E_SYSTEM, 1, EXD_CYLINDER},
    {"SystemQueue", E_SYSTEM, 0, EXD_STADIUM}, {"SystemQueue_Ext", E_SYSTEM, 1, EXD_STADIUM},
    {"Container", E_CONTAINER, 0, EXD_RECT}, {"Container_Ext", E_CONTAINER, 1, EXD_RECT}, {"ContainerDb", E_CONTAINER, 0, EXD_CYLINDER}, {"ContainerDb_Ext", E_CONTAINER, 1, EXD_CYLINDER},
    {"ContainerQueue", E_CONTAINER, 0, EXD_STADIUM}, {"ContainerQueue_Ext", E_CONTAINER, 1, EXD_STADIUM},
    {"Component", E_COMPONENT, 0, EXD_RECT}, {"Component_Ext", E_COMPONENT, 1, EXD_RECT}, {"ComponentDb", E_COMPONENT, 0, EXD_CYLINDER}, {"ComponentDb_Ext", E_COMPONENT, 1, EXD_CYLINDER},
    {"ComponentQueue", E_COMPONENT, 0, EXD_STADIUM}, {"ComponentQueue_Ext", E_COMPONENT, 1, EXD_STADIUM},
    {"Boundary", E_BOUNDARY, 0, EXD_RECT}, {"Enterprise_Boundary", E_BOUNDARY, 0, EXD_RECT}, {"System_Boundary", E_BOUNDARY, 0, EXD_RECT},
    {"Container_Boundary", E_BOUNDARY, 0, EXD_RECT}, {"Deployment_Node", E_NODE, 0, EXD_RECT}, {"Node", E_NODE, 0, EXD_RECT}, {"Node_L", E_NODE, 0, EXD_RECT}, {"Node_R", E_NODE, 0, EXD_RECT},
};

static void statement(CC *c, const char *s, size_t n) {
    size_t p = 0, w;
    char *val[C4_ARGS], *name[C4_ARGS];
    int na, i;
    while (n && (s[n - 1] == ' ' || s[n - 1] == '\t' || s[n - 1] == ';')) n--;
    if (!n) return;
    if (n == 1 && s[0] == '}') {
        if (c->cur < 0) { dg_fail(c->d, "} without a boundary"); return; }
        c->cur = c->e[c->cur].parent;
        return;
    }
    if ((n >= 5 && !strncmp(s, "title", 5) && (n == 5 || s[5] == ' ')) ) { free(c->d->title); c->d->title = dg_clean_label(s + 5, n - 5); return; }
    if (n >= 8 && (!strncmp(s, "accTitle", 8) || !strncmp(s, "accDescr", 8))) return;
    while (p < n && s[p] != '(' && s[p] != ' ') p++;
    w = p;
    while (p < n && s[p] == ' ') p++;
    if (p >= n || s[p] != '(') { dg_fail(c->d, "unknown line: %.*s", (int)(n > 30 ? 30 : n), s); return; }
    na = args(c->d, s, n, &p, val, name);
    if (na < 0) return;
    while (p < n && s[p] == ' ') p++;
    for (i = 0; i < (int)(sizeof ELEMENTS / sizeof ELEMENTS[0]); i++) {
        const char *id;
        CEl *e;
        if (strlen(ELEMENTS[i].name) != w || strncmp(s, ELEMENTS[i].name, w)) continue;
        id = pos_arg(val, name, na, 0);
        if (!id || !*id) { dg_fail(c->d, "%s needs an id", ELEMENTS[i].name); goto out; }
        if (find(c, id) >= 0) { dg_fail(c->d, "%s is defined twice", id); goto out; }
        if (c->ne >= C4_MAX) { dg_fail(c->d, "more than %d elements", C4_MAX); goto out; }
        {
            CEl *t = realloc(c->e, (size_t)(c->ne + 1) * sizeof *t);
            if (!t) { dg_fail(c->d, "out of memory"); goto out; }
            c->e = t;
        }
        e = &c->e[c->ne];
        memset(e, 0, sizeof *e);
        e->kind = ELEMENTS[i].kind; e->ext = ELEMENTS[i].ext; e->shape = ELEMENTS[i].shape; e->parent = c->cur;
        e->boundary = e->kind == E_BOUNDARY || e->kind == E_NODE;
        e->id = dg_strndup(id, strlen(id));
        { const char *l = pos_arg(val, name, na, 1); e->label = dg_strndup(l ? l : id, strlen(l ? l : id)); }
        if (e->boundary) {   /* Boundary(id, label, type), Deployment_Node(id, label, type, descr) */
            const char *t = pos_arg(val, name, na, 2), *dsc = pos_arg(val, name, na, 3);
            if (!t && e->kind == E_BOUNDARY) t = !strncmp(s, "Enterprise", 10) ? "Enterprise" : !strncmp(s, "System_", 7) ? "System" : !strncmp(s, "Container_", 10) ? "Container" : NULL;
            if (t && *t) e->type = dg_strndup(t, strlen(t));
            if (dsc && *dsc) e->descr = dg_strndup(dsc, strlen(dsc));
        } else if (e->kind == E_PERSON || e->kind == E_SYSTEM) {   /* (id, label, descr) */
            const char *dsc = pos_arg(val, name, na, 2);
            if (dsc && *dsc) e->descr = dg_strndup(dsc, strlen(dsc));
        } else {   /* Container and Component: (id, label, techn, descr) */
            const char *t = pos_arg(val, name, na, 2), *dsc = pos_arg(val, name, na, 3);
            if (t && *t) e->techn = dg_strndup(t, strlen(t));
            if (dsc && *dsc) e->descr = dg_strndup(dsc, strlen(dsc));
        }
        c->ne++;
        if (e->boundary) {
            if (p < n && s[p] == '{') { c->cur = c->ne - 1; p++; }
            while (p < n && s[p] == ' ') p++;
            if (p < n && s[p] == '}') { c->cur = c->e[c->ne - 1].parent; p++; }
        }
        if (p < n) dg_fail(c->d, "unexpected text after %s: %.*s", ELEMENTS[i].name, (int)(n - p > 20 ? 20 : n - p), s + p);
        goto out;
    }
    if ((w >= 3 && !strncmp(s, "Rel", 3)) || (w == 5 && !strncmp(s, "BiRel", 5))) {
        int back = w >= 8 && !strncmp(s, "Rel_Back", 8), both = s[0] == 'B', idx = !strncmp(s, "RelIndex", 8) && w == 8, a, b;
        const char *from = pos_arg(val, name, na, idx), *to = pos_arg(val, name, na, idx + 1), *lab = pos_arg(val, name, na, idx + 2), *techn = pos_arg(val, name, na, idx + 3);
        CRel *r;
        if (!from || !to) { dg_fail(c->d, "a relationship needs two ids"); goto out; }
        a = find(c, from); b = find(c, to);
        if (a < 0 || b < 0) { dg_fail(c->d, "no element %s", a < 0 ? from : to); goto out; }
        if (c->nr >= C4_MAX * 4) { dg_fail(c->d, "too many relationships"); goto out; }
        if (c->nr == c->capr) { int nc = c->capr ? c->capr * 2 : 8; CRel *t = realloc(c->r, (size_t)nc * sizeof *t); if (!t) { dg_fail(c->d, "out of memory"); goto out; } c->r = t; c->capr = nc; }
        r = &c->r[c->nr++];
        memset(r, 0, sizeof *r);
        r->a = a; r->b = b; r->both = both; r->back = back;
        r->label = lab && *lab ? dg_strndup(lab, strlen(lab)) : NULL;
        r->techn = techn && *techn ? dg_strndup(techn, strlen(techn)) : NULL;
        goto out;
    }
    if (w == 18 && !strncmp(s, "UpdateElementStyle", 18)) {
        const char *id = pos_arg(val, name, na, 0);
        int k = id ? find(c, id) : -1;
        if (k >= 0) { c->e[k].bg = color_arg(c->d, val, name, na, "bgColor"); c->e[k].border = color_arg(c->d, val, name, na, "borderColor"); c->e[k].font = color_arg(c->d, val, name, na, "fontColor"); }
        goto out;
    }
    if (w == 14 && !strncmp(s, "UpdateRelStyle", 14)) {
        const char *from = pos_arg(val, name, na, 0), *to = pos_arg(val, name, na, 1), *v;
        int a = from ? find(c, from) : -1, b = to ? find(c, to) : -1, k;
        for (k = 0; k < c->nr; k++) if (c->r[k].a == a && c->r[k].b == b) {
            c->r[k].text = color_arg(c->d, val, name, na, "textColor"); c->r[k].line = color_arg(c->d, val, name, na, "lineColor");
            if ((v = named(val, name, na, "offsetX")) != NULL) c->r[k].ox = (float)atof(v) / 16.0f;
            if ((v = named(val, name, na, "offsetY")) != NULL) c->r[k].oy = (float)atof(v) / 16.0f;
        }
        goto out;
    }
    if (w == 18 && !strncmp(s, "UpdateLayoutConfig", 18)) {
        const char *v;
        if ((v = named(val, name, na, "c4ShapeInRow")) != NULL && atoi(v) >= 1) c->shape_row = atoi(v);
        if ((v = named(val, name, na, "c4BoundaryInRow")) != NULL && atoi(v) >= 1) c->boundary_row = atoi(v);
        goto out;
    }
    if ((w >= 6 && !strncmp(s, "Update", 6)) || (w >= 3 && !strncmp(s, "Add", 3))) goto out;   /* UpdateBoundaryStyle, AddElementTag ...: read, not drawn */
    dg_fail(c->d, "unknown statement: %.*s", (int)w, s);
out:
    for (i = 0; i < na; i++) { free(val[i]); free(name[i]); }
}

#define C4W 13.5f
#define C4GAP 2.5f
#define C4PAD 1.2f

static void text_lines(CC *c, const CEl *e, char **kindline, char **nm, char **tech, char **dsc) {
    static const char *const kinds[] = { "person", "system", "container", "component" };
    char buf[64];
    snprintf(buf, sizeof buf, "\xC2\xAB%s%s\xC2\xBB", e->ext ? "external_" : "", kinds[e->kind]);
    *kindline = dg_strndup(buf, strlen(buf));
    *nm = dg_wrap(c->d, e->label, 1.0f, C4W - 1.6f);
    *tech = NULL;
    if (e->techn) { char *t = malloc(strlen(e->techn) + 3); if (t) { sprintf(t, "[%s]", e->techn); *tech = dg_wrap(c->d, t, 0.8f, C4W - 1.6f); free(t); } }
    *dsc = e->descr ? dg_wrap(c->d, e->descr, 0.8f, C4W - 1.6f) : NULL;
}

static void measure_el(CC *c, CEl *e) {
    char *k, *nm, *te, *ds;
    float h = e->kind == E_PERSON ? 3.2f : 1.0f, th;
    text_lines(c, e, &k, &nm, &te, &ds);
    h += 1.1f;
    if (nm) { dg_text_size(c->d, nm, strlen(nm), 1.0f, NULL, &th); h += th + 0.2f; }
    if (te) { dg_text_size(c->d, te, strlen(te), 0.8f, NULL, &th); h += th + 0.2f; }
    if (ds) { dg_text_size(c->d, ds, strlen(ds), 0.8f, NULL, &th); h += th + 0.3f; }
    h += 0.8f;
    if (e->shape == EXD_CYLINDER) h += 1.2f;
    if (h < 5.0f) h = 5.0f;
    e->w = C4W; e->h = h;
    free(k); free(nm); free(te); free(ds);
}

/* sizes and places the content of boundary `b` (-1: the whole diagram) from (x, y); returns its content's size */
static void layout(CC *c, int b, float x, float y, float *cw, float *ch) {
    int i, col = 0;
    float rx = x, ry = y, rowh = 0, maxw = 0, head = 0;
    for (i = 0; i < c->ne; i++) {   /* the elements: rows of shape_row */
        CEl *e = &c->e[i];
        if (e->parent != b || e->boundary) continue;
        measure_el(c, e);
        if (col == c->shape_row) { ry += rowh + C4GAP; rx = x; rowh = 0; col = 0; }
        e->x = rx; e->y = ry;
        rx += e->w + C4GAP; col++;
        if (e->h > rowh) rowh = e->h;
        if (rx - C4GAP - x > maxw) maxw = rx - C4GAP - x;
    }
    if (col) { ry += rowh + C4GAP; head = 1; }
    rx = x; rowh = 0; col = 0;
    for (i = 0; i < c->ne; i++) {   /* then the boundaries: rows of boundary_row */
        CEl *e = &c->e[i];
        float iw, ih, top;
        if (e->parent != b || !e->boundary) continue;
        if (col == c->boundary_row) { ry += rowh + C4GAP; rx = x; rowh = 0; col = 0; }
        top = 2.6f;
        if (e->type) { float th; dg_text_size(c->d, e->type, strlen(e->type), 0.8f, NULL, &th); top += th; }
        layout(c, i, rx + C4PAD, ry + top, &iw, &ih);
        e->x = rx; e->y = ry;
        e->w = (iw > 10.0f ? iw : 10.0f) + 2 * C4PAD;
        { float lw; dg_text_size(c->d, e->label, strlen(e->label), 1.0f, &lw, NULL); if (lw + 2 * C4PAD > e->w) e->w = lw + 2 * C4PAD; }
        e->h = top + ih + C4PAD;
        rx += e->w + C4GAP; col++;
        if (e->h > rowh) rowh = e->h;
        if (rx - C4GAP - x > maxw) maxw = rx - C4GAP - x;
        head = 1;
    }
    if (col) ry += rowh + C4GAP;
    *cw = maxw; *ch = head ? ry - C4GAP - y : 0;
}

int dg_c4(ExDiagram *d, DgLines *L) {
    CC c;
    const char *line;
    size_t ln;
    int i;
    memset(&c, 0, sizeof c);
    c.d = d; c.cur = -1; c.shape_row = 4; c.boundary_row = 2;
    while (!d->has_err && dg_next_line(L, &line, &ln)) statement(&c, line, ln);
    if (!d->has_err && c.cur >= 0) dg_fail(d, "a boundary is not closed with }");
    if (d->has_err) goto done;
    if (c.ne == 0) { d->w = d->h = 2.0f; goto done; }
    {
        float cw, ch;
        layout(&c, -1, 0, 0, &cw, &ch);
    }
    for (i = 0; i < c.ne; i++) {   /* the boundaries first */
        const CEl *e = &c.e[i];
        size_t b0 = d->n;
        if (e->boundary) {
            ExDItem *bx = dg_box(d, EXD_RECT, e->x, e->y, e->w, e->h, EXD_C_NONE, e->border ? e->border : EXD_C_MUTED);
            if (bx && e->kind == E_BOUNDARY) bx->dash = 1;
            dg_label(d, e->x + C4PAD, e->y + 1.2f, e->label, strlen(e->label), 1, 1.0f, e->font ? e->font : EXD_C_TEXT, 1);
            if (e->type) { char t[200]; snprintf(t, sizeof t, "[%s]", e->type); dg_label(d, e->x + C4PAD, e->y + 2.3f, t, strlen(t), 1, 0.8f, EXD_C_MUTED, 0); }
            if (b0 < d->n && e->bg) d->items[b0].fill = (uint8_t)e->bg;
        }
    }
    for (i = 0; i < c.nr; i++) {   /* the relationships: straight arrows between the outlines, under the boxes */
        const CRel *r = &c.r[i];
        const CEl *a = &c.e[r->a], *b = &c.e[r->b];
        float p[4];
        if (r->a == r->b) continue;
        dg_clip_box(a->x + a->w / 2.0f, a->y + a->h / 2.0f, a->w, a->h, EXD_RECT, b->x + b->w / 2.0f, b->y + b->h / 2.0f, &p[0], &p[1]);
        dg_clip_box(b->x + b->w / 2.0f, b->y + b->h / 2.0f, b->w, b->h, EXD_RECT, a->x + a->w / 2.0f, a->y + a->h / 2.0f, &p[2], &p[3]);
        dg_line(d, p, 2, r->line ? r->line : EXD_C_LINE, 0, r->both || r->back ? EXD_H_ARROW : EXD_H_NONE, r->back ? EXD_H_NONE : EXD_H_ARROW);
    }
    for (i = 0; i < c.ne; i++) {   /* then the elements */
        const CEl *e = &c.e[i];
        if (e->boundary) continue;
        {
            int fill = e->bg ? e->bg : e->ext ? EXD_C_MUTED : e->kind == E_PERSON || e->kind == E_SYSTEM ? EXD_C_ACCENT : e->kind == E_CONTAINER ? EXD_C_CAT + 0 : EXD_C_CAT + 6;
            char *k, *nm, *te, *ds;
            float y = e->y + (e->kind == E_PERSON ? 3.2f : 1.0f), th;
            ExDItem *t;
            dg_box(d, e->shape, e->x, e->y, e->w, e->h, fill, e->border ? e->border : fill);
            if (e->kind == E_PERSON) dg_box(d, EXD_ELLIPSE, e->x + e->w / 2.0f - 1.2f, e->y + 0.5f, 2.4f, 2.4f, EXD_C_PANEL, EXD_C_NONE);   /* a head */
            text_lines(&c, e, &k, &nm, &te, &ds);
            if (e->shape == EXD_CYLINDER) y += 1.0f;
#define TXT(str, size, bold) do { if (str) { dg_text_size(d, str, strlen(str), size, NULL, &th); t = dg_label(d, e->x + e->w / 2.0f, dg_first_line_y(y + th / 2.0f, str, size), str, strlen(str), 0, size, e->font ? e->font : EXD_C_BEST, bold); if (t && !e->font) t->fill = (uint8_t)fill; y += th + 0.2f; } } while (0)
            TXT(k, 0.75f, 0);
            y += 0.1f;
            TXT(nm, 1.0f, 1);
            TXT(te, 0.8f, 0);
            y += 0.1f;
            TXT(ds, 0.8f, 0);
#undef TXT
            free(k); free(nm); free(te); free(ds);
        }
    }
    for (i = 0; i < c.nr; i++) {   /* their labels, over everything */
        const CRel *r = &c.r[i];
        const CEl *a = &c.e[r->a], *b = &c.e[r->b];
        float p[4];
        char buf[600];
        size_t first = d->n, q;
        if (r->a == r->b || (!r->label && !r->techn)) continue;
        dg_clip_box(a->x + a->w / 2.0f, a->y + a->h / 2.0f, a->w, a->h, EXD_RECT, b->x + b->w / 2.0f, b->y + b->h / 2.0f, &p[0], &p[1]);
        dg_clip_box(b->x + b->w / 2.0f, b->y + b->h / 2.0f, b->w, b->h, EXD_RECT, a->x + a->w / 2.0f, a->y + a->h / 2.0f, &p[2], &p[3]);
        snprintf(buf, sizeof buf, "%s%s%s%s%s", r->label ? r->label : "", r->label && r->techn ? "\n" : "", r->techn ? "[" : "", r->techn ? r->techn : "", r->techn ? "]" : "");
        dg_edge_label(d, (p[0] + p[2]) / 2.0f + r->ox, (p[1] + p[3]) / 2.0f + r->oy, buf, 0.8f);
        if (r->text) for (q = first; q < d->n; q++) if (d->items[q].kind == EXD_TEXT) d->items[q].stroke = (uint8_t)r->text;
    }
    dg_finalize(d, 0.8f);
done:
    for (i = 0; i < c.ne; i++) { free(c.e[i].id); free(c.e[i].label); free(c.e[i].techn); free(c.e[i].descr); free(c.e[i].type); }
    for (i = 0; i < c.nr; i++) { free(c.r[i].label); free(c.r[i].techn); }
    free(c.e); free(c.r);
    return d->has_err ? -1 : 0;
}
