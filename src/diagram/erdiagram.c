/* Mermaid entity-relationship diagrams (6d-iii): entities with attributes (type, name, keys PK FK UK, comment), relationships `A ||--o{ B : label` with the
 * four cardinalities on each side (drawn as crow's-foot marks) and a solid (identifying) or dashed (non-identifying) line, `direction`. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "diagram_internal.h"

typedef struct EAttr { char *type, *name, *keys, *comment; } EAttr;
typedef struct EEnt { char *id, *label, *cls; DgStyle own; EAttr *a; int na, capa; float w, h, cw[4]; } EEnt;
typedef struct ERel { int a, b, ha, hb, dash; char *label; } ERel;
typedef struct EC { ExDiagram *d; EEnt *e; int ne; ERel *r; int nr, capr; int dir, in_body, depth; DgClasses cls; } EC;

static int is_id_char(unsigned char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || c == '-' || c >= 0x80; }

static int ent_for(EC *c, const char *id, size_t n) {
    int i;
    EEnt *t;
    for (i = 0; i < c->ne; i++) if (strlen(c->e[i].id) == n && !memcmp(c->e[i].id, id, n)) return i;
    if (c->ne >= 300) { dg_fail(c->d, "more than 300 entities"); return -1; }
    t = realloc(c->e, (size_t)(c->ne + 1) * sizeof *t);
    if (!t) { dg_fail(c->d, "out of memory"); return -1; }
    c->e = t;
    memset(&c->e[c->ne], 0, sizeof c->e[0]);
    c->e[c->ne].id = dg_strndup(id, n);
    return c->ne++;
}

static char *word(const char **s, const char *end) {   /* the next blank-separated word, or a quoted text */
    const char *p = *s, *st;
    char *w;
    while (p < end && (*p == ' ' || *p == '\t')) p++;
    if (p >= end) { *s = p; return NULL; }
    if (*p == '"') {
        st = ++p;
        while (p < end && *p != '"') p++;
        w = dg_strndup(st, (size_t)(p - st));
        if (p < end) p++;
    } else {
        st = p;
        while (p < end && *p != ' ' && *p != '\t' && *p != ',') p++;
        w = dg_strndup(st, (size_t)(p - st));
    }
    *s = p;
    return w;
}

static void add_attr(EC *c, EEnt *en, const char *s, size_t n) {
    const char *end = s + n;
    EAttr at;
    char *k;
    memset(&at, 0, sizeof at);
    at.type = word(&s, end);
    at.name = word(&s, end);
    if (!at.type || !at.name) { dg_fail(c->d, "an attribute needs a type and a name"); free(at.type); free(at.name); return; }
    for (;;) {
        while (s < end && (*s == ' ' || *s == '\t' || *s == ',')) s++;
        if (s >= end) break;
        if (*s == '"') { at.comment = word(&s, end); break; }
        k = word(&s, end);
        if (!k) break;
        if (strcmp(k, "PK") && strcmp(k, "FK") && strcmp(k, "UK")) { dg_fail(c->d, "unknown key: %s", k); free(k); free(at.type); free(at.name); free(at.keys); return; }
        if (at.keys) { char *t = malloc(strlen(at.keys) + strlen(k) + 3); if (t) { sprintf(t, "%s, %s", at.keys, k); free(at.keys); at.keys = t; } free(k); }
        else at.keys = k;
    }
    {
        EAttr *t;
        if (en->na == en->capa) { int nc = en->capa ? en->capa * 2 : 4; t = realloc(en->a, (size_t)nc * sizeof *t); if (!t) { dg_fail(c->d, "out of memory"); return; } en->a = t; en->capa = nc; }
        en->a[en->na++] = at;
    }
}

static int card(char x, char y) {   /* the two characters of a cardinality, written on either side of the line (Mermaid reads |o and o| alike) */
    if (x == '|' && y == '|') return EXD_H_ONLY_ONE;
    if ((x == '|' && y == 'o') || (x == 'o' && y == '|')) return EXD_H_ZERO_ONE;
    if ((x == '}' && y == '|') || (x == '|' && y == '{')) return EXD_H_ONE_MANY;
    if ((x == '}' && y == 'o') || (x == 'o' && y == '{')) return EXD_H_ZERO_MANY;
    return 0;
}

/* a cardinality in words (`only one`, `zero or more`, `1+`, `many(0)`); returns its mark and moves *p past it, or 0 */
static int card_words(const char *s, size_t n, size_t *p) {
    static const struct { const char *w; int h; } words[] = {
        {"only one", EXD_H_ONLY_ONE}, {"one or zero", EXD_H_ZERO_ONE}, {"zero or one", EXD_H_ZERO_ONE}, {"one or more", EXD_H_ONE_MANY}, {"one or many", EXD_H_ONE_MANY},
        {"many(1)", EXD_H_ONE_MANY}, {"1+", EXD_H_ONE_MANY}, {"zero or more", EXD_H_ZERO_MANY}, {"zero or many", EXD_H_ZERO_MANY}, {"many(0)", EXD_H_ZERO_MANY}, {"0+", EXD_H_ZERO_MANY},
        {"1", EXD_H_ONLY_ONE},
    };
    size_t k;
    for (k = 0; k < sizeof words / sizeof words[0]; k++) {
        size_t l = strlen(words[k].w);
        if (n - *p >= l && !strncmp(s + *p, words[k].w, l) && (*p + l == n || s[*p + l] == ' ')) { *p += l; return words[k].h; }
    }
    return 0;
}

/* an entity: a name (letters, digits, - and _, or a quoted text), then an optional [alias] and :::class */
static int ent_ref(EC *c, const char *s, size_t n, size_t *pp) {
    size_t p = *pp, st = p;
    int a;
    if (p < n && s[p] == '"') {
        size_t e = p + 1;
        while (e < n && s[e] != '"') e++;
        if (e >= n) { dg_fail(c->d, "a quoted name is not closed"); return -1; }
        a = ent_for(c, s + p + 1, e - p - 1);
        if (a >= 0 && !c->e[a].label) c->e[a].label = dg_clean_label(s + p, e + 1 - p);
        p = e + 1;
    } else {
        while (p < n && is_id_char((unsigned char)s[p]) && !(s[p] == '-' && p + 1 < n && (s[p + 1] == '-' || s[p + 1] == '|' || s[p + 1] == 'o' || s[p + 1] == '}'))) p++;
        if (p == st) return -2;
        a = ent_for(c, s + st, p - st);
    }
    if (a < 0) return -1;
    if (p < n && s[p] == '[') {   /* an alias: p[Person] */
        size_t e = p;
        while (e < n && s[e] != ']') e++;
        if (e >= n) { dg_fail(c->d, "an alias is not closed"); return -1; }
        free(c->e[a].label);
        c->e[a].label = dg_clean_label(s + p + 1, e - p - 1);
        p = e + 1;
    }
    if (n - p >= 3 && !strncmp(s + p, ":::", 3)) { size_t c0 = p + 3; p = c0; while (p < n && (is_id_char((unsigned char)s[p]) || s[p] == ',')) p++; dg_add_classes(&c->e[a].cls, s + c0, p - c0); }
    *pp = p;
    return a;
}

static int kw(const char *s, size_t n, const char *w) { size_t l = strlen(w); return n >= l && !strncmp(s, w, l) && (n == l || s[l] == ' ' || s[l] == '\t'); }

static void statement(EC *c, const char *s, size_t n) {
    size_t p = 0;
    int a, b;
    while (n && (*s == ' ' || *s == '\t')) { s++; n--; }
    while (n && (s[n - 1] == ' ' || s[n - 1] == '\t' || s[n - 1] == ';')) n--;
    if (!n) return;
    if (c->in_body >= 0) {
        if (n == 1 && s[0] == '}') { c->in_body = -1; return; }
        add_attr(c, &c->e[c->in_body], s, n);
        return;
    }
    if (kw(s, n, "erDiagram")) return;
    if (kw(s, n, "direction")) {
        size_t q = 9;
        while (q < n && s[q] == ' ') q++;
        if (c->depth > 0) return;                                  /* a direction inside a group is for that group (not drawn as groups yet) */
        if (n - q >= 2) { if (!strncmp(s + q, "LR", 2)) c->dir = 2; else if (!strncmp(s + q, "RL", 2)) c->dir = 3; else if (!strncmp(s + q, "BT", 2)) c->dir = 1; else if (!strncmp(s + q, "TB", 2) || !strncmp(s + q, "TD", 2)) c->dir = 0; else dg_fail(c->d, "unknown direction"); }
        return;
    }
    if (kw(s, n, "subgraph")) { c->depth++; return; }               /* groups: their entities are drawn, the box around them is not (ISSUES 68) */
    if (n == 3 && !strncmp(s, "end", 3) && c->depth > 0) { c->depth--; return; }
    if (kw(s, n, "classDef")) { dg_classdef(&c->cls, s + 8, n - 8); return; }
    if (kw(s, n, "style") || kw(s, n, "class")) {   /* `style A fill:...`, `class A,B name` */
        int is_class = s[1] == 'l';
        size_t q = 5, e, k;
        while (q < n && s[q] == ' ') q++;
        e = q;
        while (e < n && s[e] != ' ') e++;
        for (k = q; k < e; ) {
            size_t z = k;
            int idx;
            while (z < e && s[z] != ',') z++;
            if (z > k && (idx = ent_for(c, s + k, z - k)) >= 0) { if (is_class) dg_add_classes(&c->e[idx].cls, s + e, n - e); else dg_style_parse(s + e, n - e, &c->e[idx].own); }
            k = z + 1;
        }
        return;
    }
    if ( kw(s, n, "accTitle") || kw(s, n, "accDescr") || kw(s, n, "title") || (n >= 9 && !strncmp(s, "accTitle:", 9)) || (n >= 9 && !strncmp(s, "accDescr:", 9)) || (n >= 6 && !strncmp(s, "title:", 6))) return;
    a = ent_ref(c, s, n, &p);
    if (a == -2) { dg_fail(c->d, "unknown line: %.*s", (int)(n > 30 ? 30 : n), s); return; }
    if (a < 0) return;
    while (p < n && s[p] == ' ') p++;
    if (p >= n) return;
    if (s[p] == '{') { c->in_body = a; if (n > p + 1) { size_t rn = n - p - 1; const char *rest = s + p + 1; while (rn && (rest[rn - 1] == ' ' || rest[rn - 1] == '\t')) rn--; while (rn && (rest[0] == ' ' || rest[0] == '\t')) { rest++; rn--; } if (rn && rest[rn - 1] == '}') { c->in_body = -1; rn--; } while (rn && rest[rn - 1] == ' ') rn--; if (rn) add_attr(c, &c->e[a], rest, rn); } return; }
    {   /* a relationship: ||--o{ (or ..), or words: `only one to zero or more`, `optionally to` for a dashed line */
        int ha = 0, hb = 0, dash = 0;
        if (n - p >= 6 && ((s[p + 2] == '-' && s[p + 3] == '-') || (s[p + 2] == '.' && s[p + 3] == '.'))) {
            ha = card(s[p], s[p + 1]); hb = card(s[p + 4], s[p + 5]); dash = s[p + 2] == '.';
            if (!ha || !hb) { dg_fail(c->d, "unknown cardinality in %.6s", s + p); return; }
            p += 6;
        } else if ((ha = card_words(s, n, &p)) != 0) {
            while (p < n && s[p] == ' ') p++;
            if (kw(s + p, n - p, "optionally")) { dash = 1; p += 10; while (p < n && s[p] == ' ') p++; }
            if (!kw(s + p, n - p, "to")) { dg_fail(c->d, "`to` was expected in the relationship"); return; }
            p += 2;
            while (p < n && s[p] == ' ') p++;
            if (!(hb = card_words(s, n, &p))) { dg_fail(c->d, "a cardinality was expected after `to`"); return; }
        } else { dg_fail(c->d, "a relationship such as ||--o{ was expected: %.*s", (int)(n - p > 12 ? 12 : n - p), s + p); return; }
        while (p < n && s[p] == ' ') p++;
        b = ent_ref(c, s, n, &p);
        if (b == -2) { dg_fail(c->d, "an entity was expected after the relationship"); return; }
        if (b < 0) return;
        while (p < n && s[p] == ' ') p++;
        {
            ERel *t;
            char *label = NULL;
            if (p < n && s[p] == ':') label = dg_clean_label(s + p + 1, n - p - 1);
            else if (p < n) { dg_fail(c->d, "unexpected text after the relationship: %.*s", (int)(n - p > 20 ? 20 : n - p), s + p); return; }
            if (c->nr == c->capr) { int nc = c->capr ? c->capr * 2 : 8; t = realloc(c->r, (size_t)nc * sizeof *t); if (!t) { dg_fail(c->d, "out of memory"); free(label); return; } c->r = t; c->capr = nc; }
            c->r[c->nr].a = a; c->r[c->nr].b = b; c->r[c->nr].ha = ha; c->r[c->nr].hb = hb; c->r[c->nr].dash = dash; c->r[c->nr].label = label;
            c->nr++;
        }
    }
}

int dg_er(ExDiagram *d, DgLines *L) {
    EC c;
    LgGraph g;
    const char *line;
    size_t ln;
    int i, j, k;
    memset(&c, 0, sizeof c);
    memset(&g, 0, sizeof g);
    c.d = d; c.in_body = -1;
    while (!d->has_err && dg_next_line(L, &line, &ln)) statement(&c, line, ln);
    if (!d->has_err && c.in_body >= 0) dg_fail(d, "an entity body is not closed with }");
    if (!d->has_err && c.ne == 0) d->w = d->h = 2.0f;
    if (d->has_err || c.ne == 0) goto done;
    for (i = 0; i < c.ne; i++) {
        EEnt *en = &c.e[i];
        const char *name = en->label ? en->label : en->id;
        float tw, th, cols = 0;
        dg_text_size(d, name, strlen(name), 1.0f, &tw, &th);
        for (k = 0; k < 4; k++) en->cw[k] = 0;
        for (j = 0; j < en->na; j++) {
            float w;
            const char *f[4];
            f[0] = en->a[j].type; f[1] = en->a[j].name; f[2] = en->a[j].keys; f[3] = en->a[j].comment;
            for (k = 0; k < 4; k++) if (f[k]) { dg_text_size(d, f[k], strlen(f[k]), 0.95f, &w, NULL); if (w > en->cw[k]) en->cw[k] = w; }
        }
        for (k = 0; k < 4; k++) if (en->cw[k] > 0) cols += en->cw[k] + (cols > 0 ? 1.0f : 0.0f);
        en->w = (tw + 2.0f > cols + 1.6f ? tw + 2.0f : cols + 1.6f);
        if (en->w < 5.0f) en->w = 5.0f;
        en->h = th + 1.0f + (en->na ? (float)en->na * 1.35f + 0.3f : 0.0f);
        if (en->h < 2.2f) en->h = 2.2f;
    }
    g.nn = c.ne; g.ne = c.nr; g.dir = c.dir; g.nodesep = 3.0f; g.ranksep = 3.6f;
    g.nodes = calloc((size_t)c.ne, sizeof *g.nodes);
    g.edges = calloc((size_t)(c.nr ? c.nr : 1), sizeof *g.edges);
    if (!g.nodes || !g.edges) { dg_fail(d, "out of memory"); goto done; }
    for (i = 0; i < c.ne; i++) { g.nodes[i].w = c.e[i].w; g.nodes[i].h = c.e[i].h; }
    for (i = 0; i < c.nr; i++) {
        g.edges[i].a = c.r[i].a; g.edges[i].b = c.r[i].b; g.edges[i].minlen = 1;
        if (c.r[i].label) { float tw, th; dg_text_size(d, c.r[i].label, strlen(c.r[i].label), 0.9f, &tw, &th); g.edges[i].lw = tw + 0.6f; g.edges[i].lh = th + 0.3f; }
    }
    if (lg_layout(&g)) { dg_fail(d, "the diagram is too large to lay out"); goto done; }
    for (i = 0; i < c.nr; i++) {
        dg_edge_line(d, &g, i, EXD_RECT, EXD_RECT, EXD_C_LINE, c.r[i].dash, c.r[i].ha, c.r[i].hb);
        if (c.r[i].label) dg_edge_label(d, g.edges[i].lx, g.edges[i].ly, c.r[i].label, 0.9f);
    }
    for (i = 0; i < c.ne; i++) {
        const EEnt *en = &c.e[i];
        const char *name = en->label ? en->label : en->id;
        float x = g.nodes[i].x - en->w / 2.0f, y = g.nodes[i].y - en->h / 2.0f, tw, th, yy;
        size_t b0 = d->n, q;
        DgStyle sty = dg_style_of(&c.cls, en->cls, &en->own);
        dg_text_size(d, name, strlen(name), 1.0f, &tw, &th);
        dg_box(d, EXD_RECT, x, y, en->w, en->h, EXD_C_NODE_FILL, EXD_C_NODE_STROKE);
        dg_label(d, x + en->w / 2.0f, y + 0.5f + dg_line_height() / 2.0f, name, strlen(name), 0, 1.0f, EXD_C_TEXT, 1);
        yy = y + th + 1.0f;
        if (en->na) {
            float ln2[4];
            ln2[0] = x; ln2[1] = yy; ln2[2] = x + en->w; ln2[3] = yy;
            dg_line(d, ln2, 2, EXD_C_NODE_STROKE, 0, 0, 0);
        }
        for (j = 0; j < en->na; j++) {
            float cx0 = x + 0.8f, ry = yy + 0.15f + (float)j * 1.35f + 0.675f;
            const char *f[4];
            f[0] = en->a[j].type; f[1] = en->a[j].name; f[2] = en->a[j].keys; f[3] = en->a[j].comment;
            for (k = 0; k < 4; k++) if (en->cw[k] > 0) {
                if (f[k]) dg_label(d, cx0, ry, f[k], strlen(f[k]), 1, 0.95f, k == 1 ? EXD_C_TEXT : EXD_C_MUTED, 0);
                cx0 += en->cw[k] + 1.0f;
            }
        }
        if (sty.has && b0 < d->n) {   /* the style: the box, every text in it and the dividing line */
            DgStyle textonly = sty;
            textonly.has &= ~(unsigned)DGS_BOLD;
            dg_style_box(d, &d->items[b0], NULL, &sty);
            for (q = b0 + 1; q < d->n; q++) {
                if (d->items[q].kind == EXD_TEXT) dg_style_box(d, &d->items[b0], &d->items[q], &textonly);
                else if (d->items[q].kind == EXD_LINE) dg_style_line(d, &d->items[q], &sty);
            }
        }
    }
    lg_free(&g);
    dg_finalize(d, 0.8f);
done:
    free(g.nodes); free(g.edges);
    for (i = 0; i < c.ne; i++) {
        for (j = 0; j < c.e[i].na; j++) { free(c.e[i].a[j].type); free(c.e[i].a[j].name); free(c.e[i].a[j].keys); free(c.e[i].a[j].comment); }
        free(c.e[i].a); free(c.e[i].id); free(c.e[i].label); free(c.e[i].cls);
    }
    for (i = 0; i < c.nr; i++) free(c.r[i].label);
    free(c.e); free(c.r);
    dg_classes_free(&c.cls);
    return d->has_err ? -1 : 0;
}
