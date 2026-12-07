/* Mermaid requirement diagrams (2026-12-07): `requirement`, `functionalRequirement`, `interfaceRequirement`, `performanceRequirement`,
 * `physicalRequirement` and `designConstraint` blocks with `id`, `text`, `risk` (low, medium, high) and `verifymethod` (analysis, inspection, test,
 * demonstration); `element` blocks with `type` and `docref`; relationships `a - satisfies -> b` and `b <- satisfies - a` of the seven kinds (contains,
 * copies, derives, satisfies, verifies, refines, traces); `direction`, `style`, `classDef`, `class` and `:::`. Keywords are read in any case, as Mermaid
 * reads them. Each block is a box with its kind in guillemets, its name in bold and its fields under a line; a `contains` link has a circled plus
 * at the container, the others are dashed with an arrow and their kind as the label. */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "diagram_internal.h"

#define RQ_MAX 300

typedef struct RNode { char *id, *kind, *f[4], *cls; int element, defined; DgStyle own; float w, h; char *shown[4]; } RNode;
typedef struct RRel { int a, b, type; } RRel;
typedef struct RC { ExDiagram *d; RNode *n; int nn; RRel *r; int nr, capr; int dir, in_body; DgClasses cls; } RC;

static const char *const KINDS[][2] = {
    {"requirement", "Requirement"}, {"functionalRequirement", "Functional Requirement"}, {"interfaceRequirement", "Interface Requirement"},
    {"performanceRequirement", "Performance Requirement"}, {"physicalRequirement", "Physical Requirement"}, {"designConstraint", "Design Constraint"},
    {"element", "Element"},
};
static const char *const RELS[] = { "contains", "copies", "derives", "satisfies", "verifies", "refines", "traces" };
static const char *const RISKS[] = { "Low", "Medium", "High" };
static const char *const METHODS[] = { "Analysis", "Inspection", "Test", "Demonstration" };

/* `w` at s in any case, followed by the end or a character that cannot be part of a word */
static int ci_word(const char *s, size_t n, const char *w) {
    size_t l = strlen(w), i;
    if (n < l) return 0;
    for (i = 0; i < l; i++) if (tolower((unsigned char)s[i]) != tolower((unsigned char)w[i])) return 0;
    return n == l || !(isalnum((unsigned char)s[l]) || s[l] == '_');
}

static int is_name_char(unsigned char c) { return isalnum(c) || c == '_' || c == '.' || c >= 0x80; }

/* Markdown markers of a quoted name or text go: the box draws it in one style */
static char *clean(const char *s, size_t n) {
    char *t = dg_clean_label(s, n), *o, *p;
    int quoted;
    while (n && (*s == ' ' || *s == '\t')) { s++; n--; }
    quoted = n && *s == '"';
    if (!t || !quoted) return t;
    for (o = p = t; *p; p++) {
        if (*p == '*') continue;
        if (p[0] == '_' && p[1] == '_') { p++; continue; }
        *o++ = *p;
    }
    *o = 0;
    return t;
}

static int node_for(RC *c, const char *id, size_t n) {
    int i;
    RNode *t;
    for (i = 0; i < c->nn; i++) if (strlen(c->n[i].id) == n && !memcmp(c->n[i].id, id, n)) return i;
    if (c->nn >= RQ_MAX) { dg_fail(c->d, "more than %d requirements and elements", RQ_MAX); return -1; }
    t = realloc(c->n, (size_t)(c->nn + 1) * sizeof *t);
    if (!t) { dg_fail(c->d, "out of memory"); return -1; }
    c->n = t;
    memset(&c->n[c->nn], 0, sizeof c->n[0]);
    c->n[c->nn].id = dg_strndup(id, n);
    return c->nn++;
}

/* a name: a quoted text or a word; returns its node, moves *pp past it (and past :::class), -2 when there is none */
static int name_ref(RC *c, const char *s, size_t n, size_t *pp) {
    size_t p = *pp, st;
    int a;
    char *nm;
    while (p < n && s[p] == ' ') p++;
    st = p;
    if (p < n && s[p] == '"') {
        size_t e = p + 1;
        while (e < n && s[e] != '"') e++;
        if (e >= n) { dg_fail(c->d, "a quoted name is not closed"); return -1; }
        nm = clean(s + p, e + 1 - p);
        p = e + 1;
    } else {
        while (p < n && (is_name_char((unsigned char)s[p]) || (s[p] == '-' && !(p + 1 < n && (s[p + 1] == ' ' || s[p + 1] == '>'))))) p++;
        if (p == st) return -2;
        nm = dg_strndup(s + st, p - st);
    }
    if (!nm) { dg_fail(c->d, "out of memory"); return -1; }
    a = node_for(c, nm, strlen(nm));
    free(nm);
    if (a < 0) return -1;
    if (n - p >= 3 && !strncmp(s + p, ":::", 3)) { size_t c0 = p + 3; p = c0; while (p < n && (is_name_char((unsigned char)s[p]) || s[p] == ',' || s[p] == '-')) p++; dg_add_classes(&c->n[a].cls, s + c0, p - c0); }
    *pp = p;
    return a;
}

static int pick(const char *v, size_t n, const char *const *list, int count) {
    int i;
    for (i = 0; i < count; i++) if (ci_word(v, n, list[i]) && strlen(list[i]) == n) return i;
    return -1;
}

static void field(RC *c, RNode *nd, const char *s, size_t n) {
    size_t k = 0, v;
    int slot = -1;
    while (k < n && s[k] != ':') k++;
    if (k >= n) { dg_fail(c->d, "a field is `name: value`: %.*s", (int)(n > 30 ? 30 : n), s); return; }
    v = k + 1;
    while (v < n && s[v] == ' ') v++;
    while (k && s[k - 1] == ' ') k--;
    if (!nd->element) {
        if (ci_word(s, k, "id") && k == 2) slot = 0;
        else if (ci_word(s, k, "text") && k == 4) slot = 1;
        else if (ci_word(s, k, "risk") && k == 4) {
            int r = pick(s + v, n - v, RISKS, 3);
            if (r < 0) { dg_fail(c->d, "risk is low, medium or high"); return; }
            free(nd->f[2]); nd->f[2] = dg_strndup(RISKS[r], strlen(RISKS[r]));
            return;
        } else if (ci_word(s, k, "verifymethod") && k == 12) {
            int m = pick(s + v, n - v, METHODS, 4);
            if (m < 0) { dg_fail(c->d, "verifymethod is analysis, inspection, test or demonstration"); return; }
            free(nd->f[3]); nd->f[3] = dg_strndup(METHODS[m], strlen(METHODS[m]));
            return;
        }
    } else {
        if (ci_word(s, k, "type") && k == 4) slot = 0;
        else if (ci_word(s, k, "docref") && k == 6) slot = 1;
    }
    if (slot < 0) { dg_fail(c->d, "unknown field: %.*s", (int)(k > 20 ? 20 : k), s); return; }
    free(nd->f[slot]);
    nd->f[slot] = clean(s + v, n - v);
}

static void statement(RC *c, const char *s, size_t n) {
    size_t p = 0;
    int i, a, b;
    while (n && (s[n - 1] == ' ' || s[n - 1] == '\t' || s[n - 1] == ';')) n--;
    if (!n) return;
    if (c->in_body >= 0) {
        if (s[0] == '}') { c->in_body = -1; return; }
        field(c, &c->n[c->in_body], s, n);
        return;
    }
    if (ci_word(s, n, "requirementDiagram")) return;
    if (ci_word(s, n, "direction")) {
        size_t q = 9;
        while (q < n && s[q] == ' ') q++;
        if (ci_word(s + q, n - q, "TB")) c->dir = 0; else if (ci_word(s + q, n - q, "BT")) c->dir = 1;
        else if (ci_word(s + q, n - q, "LR")) c->dir = 2; else if (ci_word(s + q, n - q, "RL")) c->dir = 3;
        else dg_fail(c->d, "unknown direction");
        return;
    }
    if (ci_word(s, n, "classDef")) { dg_classdef(&c->cls, s + 8, n - 8); return; }
    if (ci_word(s, n, "style") || ci_word(s, n, "class")) {   /* `style a,b fill:...`, `class a,b name` */
        int is_class = s[1] == 'l' || s[1] == 'L';
        size_t q = 5, e, k;
        while (q < n && s[q] == ' ') q++;
        e = q;
        while (e < n && s[e] != ' ') e++;
        for (k = q; k < e; ) {
            size_t z = k;
            int idx;
            while (z < e && s[z] != ',') z++;
            if (z > k && (idx = node_for(c, s + k, z - k)) >= 0) { if (is_class) dg_add_classes(&c->n[idx].cls, s + e, n - e); else dg_style_parse(s + e, n - e, &c->n[idx].own); }
            k = z + 1;
        }
        return;
    }
    if (ci_word(s, n, "accTitle") || ci_word(s, n, "accDescr") || ci_word(s, n, "title")) return;
    for (i = 0; i < (int)(sizeof KINDS / sizeof KINDS[0]); i++) {
        size_t l = strlen(KINDS[i][0]);
        if (!ci_word(s, n, KINDS[i][0])) continue;
        p = l;
        a = name_ref(c, s, n, &p);
        if (a == -2) { dg_fail(c->d, "a name was expected after %s", KINDS[i][0]); return; }
        if (a < 0) return;
        if (c->n[a].defined) { dg_fail(c->d, "%s is defined twice", c->n[a].id); return; }
        c->n[a].defined = 1; c->n[a].element = i == 6; c->n[a].kind = (char *)KINDS[i][1];
        while (p < n && s[p] == ' ') p++;
        if (p >= n || s[p] != '{') { dg_fail(c->d, "{ was expected after the name"); return; }
        p++;
        while (p < n && s[p] == ' ') p++;
        c->in_body = a;
        if (p < n) {   /* `requirement x { id: 1 }` on one line */
            size_t e = n;
            if (s[e - 1] == '}') { e--; c->in_body = -1; }
            while (e > p && s[e - 1] == ' ') e--;
            if (e > p) field(c, &c->n[a], s + p, e - p);
        }
        return;
    }
    /* a relationship: a - type -> b, or b <- type - a */
    a = name_ref(c, s, n, &p);
    if (a == -2) { dg_fail(c->d, "unknown line: %.*s", (int)(n > 30 ? 30 : n), s); return; }
    if (a < 0) return;
    while (p < n && s[p] == ' ') p++;
    {
        int back = 0, type = -1;
        size_t t0;
        if (n - p >= 2 && s[p] == '<' && s[p + 1] == '-') { back = 1; p += 2; }
        else if (p < n && s[p] == '-') p++;
        else { dg_fail(c->d, "a relationship such as `a - satisfies -> b` was expected"); return; }
        while (p < n && s[p] == ' ') p++;
        t0 = p;
        while (p < n && isalpha((unsigned char)s[p])) p++;
        type = pick(s + t0, p - t0, RELS, 7);
        if (type < 0) { dg_fail(c->d, "unknown relationship: %.*s", (int)(p - t0 > 20 ? 20 : p - t0), s + t0); return; }
        while (p < n && s[p] == ' ') p++;
        if (back) { if (p < n && s[p] == '-') p++; else { dg_fail(c->d, "- was expected after the relationship"); return; } }
        else { if (n - p >= 2 && s[p] == '-' && s[p + 1] == '>') p += 2; else { dg_fail(c->d, "-> was expected after the relationship"); return; } }
        b = name_ref(c, s, n, &p);
        if (b == -2) { dg_fail(c->d, "a name was expected after the relationship"); return; }
        if (b < 0) return;
        while (p < n && s[p] == ' ') p++;
        if (p < n) { dg_fail(c->d, "unexpected text after the relationship: %.*s", (int)(n - p > 20 ? 20 : n - p), s + p); return; }
        if (c->nr == c->capr) { int nc = c->capr ? c->capr * 2 : 8; RRel *t = realloc(c->r, (size_t)nc * sizeof *t); if (!t) { dg_fail(c->d, "out of memory"); return; } c->r = t; c->capr = nc; }
        c->r[c->nr].a = back ? b : a; c->r[c->nr].b = back ? a : b; c->r[c->nr].type = type;
        c->nr++;
    }
}

int dg_requirement(ExDiagram *d, DgLines *L) {
    RC c;
    LgGraph g;
    const char *line;
    size_t ln;
    int i, k;
    static const char *const REQ_F[4] = { "ID: ", "Text: ", "Risk: ", "Verification: " }, *const EL_F[2] = { "Type: ", "Doc Ref: " };
    memset(&c, 0, sizeof c);
    memset(&g, 0, sizeof g);
    c.d = d; c.in_body = -1;
    while (!d->has_err && dg_next_line(L, &line, &ln)) statement(&c, line, ln);
    if (!d->has_err && c.in_body >= 0) dg_fail(d, "a block is not closed with }");
    if (!d->has_err && c.nn == 0) d->w = d->h = 2.0f;
    if (d->has_err || c.nn == 0) goto done;
    for (i = 0; i < c.nn; i++) {   /* the texts of each box and its size */
        RNode *nd = &c.n[i];
        float w, h, tw, th;
        if (!nd->kind) nd->kind = (char *)"Element";   /* named by a relationship or a style only */
        {
            char head[64];
            snprintf(head, sizeof head, "\xC2\xAB%s\xC2\xBB", nd->kind);
            dg_text_size(d, head, strlen(head), 0.85f, &w, NULL);
        }
        dg_text_size(d, nd->id, strlen(nd->id), 1.0f, &tw, NULL);
        if (tw > w) w = tw;
        h = 1.2f + dg_line_height() + 0.6f;
        for (k = 0; k < (nd->element ? 2 : 4); k++) {
            const char *lab = nd->element ? EL_F[k] : REQ_F[k];
            char *t, *wr;
            if (!nd->f[k]) continue;
            t = malloc(strlen(lab) + strlen(nd->f[k]) + 1);
            if (!t) { dg_fail(d, "out of memory"); goto done; }
            sprintf(t, "%s%s", lab, nd->f[k]);
            wr = dg_wrap(d, t, 0.9f, 22.0f);
            free(t);
            if (!wr) { dg_fail(d, "out of memory"); goto done; }
            nd->shown[k] = wr;
            dg_text_size(d, wr, strlen(wr), 0.9f, &tw, &th);
            if (tw > w) w = tw;
            h += th + 0.2f;
        }
        nd->w = w + 2.0f; if (nd->w < 8.0f) nd->w = 8.0f;
        nd->h = h + 0.5f;
    }
    g.nn = c.nn; g.ne = c.nr; g.dir = c.dir; g.nodesep = 3.0f; g.ranksep = 3.6f;
    g.nodes = calloc((size_t)c.nn, sizeof *g.nodes);
    g.edges = calloc((size_t)(c.nr ? c.nr : 1), sizeof *g.edges);
    if (!g.nodes || !g.edges) { dg_fail(d, "out of memory"); goto done; }
    for (i = 0; i < c.nn; i++) { g.nodes[i].w = c.n[i].w; g.nodes[i].h = c.n[i].h; }
    for (i = 0; i < c.nr; i++) {
        char lab[32];
        float tw, th;
        g.edges[i].a = c.r[i].a; g.edges[i].b = c.r[i].b; g.edges[i].minlen = 1;
        snprintf(lab, sizeof lab, "\xC2\xAB%s\xC2\xBB", RELS[c.r[i].type]);
        dg_text_size(d, lab, strlen(lab), 0.85f, &tw, &th);
        g.edges[i].lw = tw + 0.6f; g.edges[i].lh = th + 0.3f;
    }
    if (lg_layout(&g)) { dg_fail(d, "the diagram is too large to lay out"); goto done; }
    for (i = 0; i < c.nr; i++) {
        char lab[32];
        int contains = c.r[i].type == 0;
        dg_edge_line(d, &g, i, EXD_RECT, EXD_RECT, EXD_C_LINE, contains ? 0 : 1, contains ? EXD_H_CIRCLE_PLUS : EXD_H_NONE, contains ? EXD_H_NONE : EXD_H_ARROW);
        snprintf(lab, sizeof lab, "\xC2\xAB%s\xC2\xBB", RELS[c.r[i].type]);
        dg_edge_label(d, g.edges[i].lx, g.edges[i].ly, lab, 0.85f);
    }
    for (i = 0; i < c.nn; i++) {
        const RNode *nd = &c.n[i];
        float x = g.nodes[i].x - nd->w / 2.0f, y = g.nodes[i].y - nd->h / 2.0f, yy, th;
        size_t b0 = d->n, q;
        DgStyle sty = dg_style_of(&c.cls, nd->cls, &nd->own);
        char head[64];
        dg_box(d, EXD_RECT, x, y, nd->w, nd->h, EXD_C_NODE_FILL, EXD_C_NODE_STROKE);
        snprintf(head, sizeof head, "\xC2\xAB%s\xC2\xBB", nd->kind);
        dg_label(d, x + nd->w / 2.0f, y + 0.9f, head, strlen(head), 0, 0.85f, EXD_C_MUTED, 0);
        dg_label(d, x + nd->w / 2.0f, y + 1.2f + dg_line_height() / 2.0f + 0.3f, nd->id, strlen(nd->id), 0, 1.0f, EXD_C_TEXT, 1);
        yy = y + 1.2f + dg_line_height() + 0.6f;
        {
            float sep[4];
            sep[0] = x; sep[1] = yy; sep[2] = x + nd->w; sep[3] = yy;
            dg_line(d, sep, 2, EXD_C_NODE_STROKE, 0, 0, 0);
        }
        yy += 0.3f;
        for (k = 0; k < 4; k++) {
            if (!nd->shown[k]) continue;
            dg_text_size(d, nd->shown[k], strlen(nd->shown[k]), 0.9f, NULL, &th);
            dg_label(d, x + 1.0f, dg_first_line_y(yy + th / 2.0f, nd->shown[k], 0.9f), nd->shown[k], strlen(nd->shown[k]), 1, 0.9f, EXD_C_TEXT, 0);
            yy += th + 0.2f;
        }
        if (sty.has && b0 < d->n) {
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
    for (i = 0; i < c.nn; i++) {
        for (k = 0; k < 4; k++) { free(c.n[i].f[k]); free(c.n[i].shown[k]); }
        free(c.n[i].id); free(c.n[i].cls);
    }
    free(c.n); free(c.r);
    dg_classes_free(&c.cls);
    return d->has_err ? -1 : 0;
}
