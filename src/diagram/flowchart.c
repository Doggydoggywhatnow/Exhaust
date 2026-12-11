/* Mermaid flowcharts (6d-ii): `flowchart TD`, `graph LR` and the rest of that family: node shapes, link styles with labels and heads, chains and `&`,
 * subgraphs; `classDef`, `class`, `:::`, `style` and `linkStyle` color them, `class A internal-link` and `click A href "..."` make a node a link
 * (ex_diagram_link). The layout is the layered one of layered.c; links are curved (dg_basis). */
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "diagram_internal.h"

typedef struct FNode { char *id, *label, *cls, *href; int shape; int sub; float w, h; DgStyle own; } FNode;
typedef struct FEdge { int a, b, style, hend, hstart; char *label; } FEdge;
typedef struct FSub { char *id, *title, *cls; int parent, depth, dir; float x0, y0, x1, y1; int has; DgStyle own; } FSub;
typedef struct FC {
    ExDiagram *d;
    FNode *n; int nn, capn;
    FEdge *e; int ne, cape;
    FSub *s; int ns, caps;
    int cur_sub, dir;
    char **eids; int neids;      /* the ids given to links (`A e1@--> B`), so that `e1@{ ... }` is not read as a node */
    DgClasses cls;               /* classDef */
    struct { int idx; DgStyle st; } *ls; int nls;   /* linkStyle: the link's number (-1 for default) and its style */
} FC;

#define SH_RECT EXD_RECT

static int is_id_char(unsigned char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || c >= 0x80; }

static int find_node(FC *c, const char *id, size_t n) {
    int i;
    for (i = 0; i < c->nn; i++) if (strlen(c->n[i].id) == n && !memcmp(c->n[i].id, id, n)) return i;
    return -1;
}

static int node_for(FC *c, const char *id, size_t n) {
    int i = find_node(c, id, n);
    if (i >= 0) return i;
    if (c->nn >= DG_MAX_NODES) { dg_fail(c->d, "more than %d nodes", DG_MAX_NODES); return -1; }
    if (c->nn == c->capn) {
        int nc = c->capn ? c->capn * 2 : 16;
        FNode *t = realloc(c->n, (size_t)nc * sizeof *t);
        if (!t) { dg_fail(c->d, "out of memory"); return -1; }
        c->n = t; c->capn = nc;
    }
    memset(&c->n[c->nn], 0, sizeof c->n[0]);
    c->n[c->nn].id = dg_strndup(id, n);
    c->n[c->nn].shape = SH_RECT;
    c->n[c->nn].sub = -1;
    return c->nn++;
}

static void skip_ws(const char *s, size_t n, size_t *p) { while (*p < n && (s[*p] == ' ' || s[*p] == '\t')) (*p)++; }

static const struct { const char *open, *close, *close2; int shape; } shapes[] = {
    {"(((", ")))", NULL, EXD_DOUBLE_CIRCLE}, {"((", "))", NULL, EXD_ELLIPSE}, {"([", "])", NULL, EXD_STADIUM}, {"[[", "]]", NULL, EXD_SUBROUTINE},
    {"[(", ")]", NULL, EXD_CYLINDER}, {"{{", "}}", NULL, EXD_HEXAGON}, {"[/", "/]", "\\]", EXD_PARALLELOGRAM}, {"[\\", "\\]", "/]", EXD_PARALLELOGRAM_ALT},
    {"{", "}", NULL, EXD_DIAMOND}, {"(", ")", NULL, EXD_ROUND}, {"[", "]", NULL, EXD_RECT}, {">", "]", NULL, EXD_FLAG},
};

int dg_shape_at(ExDiagram *d, const char *s, size_t n, size_t *pos, int *shape, char **label) {
    size_t k, p = *pos;
    for (k = 0; k < sizeof shapes / sizeof shapes[0]; k++) {
        size_t ol = strlen(shapes[k].open);
        if (n - p >= ol && !strncmp(s + p, shapes[k].open, ol)) {
            size_t q = p + ol, text0 = q, text1 = 0;
            int in_quote = 0, found = 0, which = 1;
            while (q < n) {
                if (s[q] == '"') in_quote = !in_quote;
                if (!in_quote) {
                    size_t cl = strlen(shapes[k].close);
                    if (n - q >= cl && !strncmp(s + q, shapes[k].close, cl)) { text1 = q; q += cl; found = 1; which = 1; break; }
                    if (shapes[k].close2) { size_t c2 = strlen(shapes[k].close2); if (n - q >= c2 && !strncmp(s + q, shapes[k].close2, c2)) { text1 = q; q += c2; found = 1; which = 2; break; } }
                }
                q++;
            }
            if (!found) { dg_fail(d, "a shape is not closed: %.*s", (int)(n - p > 30 ? 30 : n - p), s + p); return -1; }
            *label = dg_clean_label(s + text0, text1 - text0);
            *shape = shapes[k].shape;
            if (which == 2) *shape = shapes[k].shape == EXD_PARALLELOGRAM ? EXD_TRAPEZOID : EXD_TRAPEZOID_ALT;   /* [/ text \] and [\ text /] */
            *pos = q;
            return 1;
        }
    }
    return 0;
}

/* The shapes of the `A@{ shape: name }` syntax, by every name Mermaid gives them; a shape Exhaust has no outline of is drawn as the nearest one. */
static const struct { const char *name; int shape; } named_shapes[] = {
    {"rect", EXD_RECT}, {"proc", EXD_RECT}, {"process", EXD_RECT}, {"rectangle", EXD_RECT}, {"div-rect", EXD_RECT}, {"div-proc", EXD_RECT}, {"divided-rectangle", EXD_RECT},
    {"divided-process", EXD_RECT}, {"lin-rect", EXD_SUBROUTINE}, {"lin-proc", EXD_SUBROUTINE}, {"lined-rectangle", EXD_SUBROUTINE}, {"lined-process", EXD_SUBROUTINE}, {"shaded-process", EXD_SUBROUTINE},
    {"notch-rect", EXD_RECT}, {"card", EXD_RECT}, {"notched-rectangle", EXD_RECT}, {"st-rect", EXD_RECT}, {"procs", EXD_RECT}, {"processes", EXD_RECT}, {"stacked-rectangle", EXD_RECT},
    {"tag-rect", EXD_RECT}, {"tag-proc", EXD_RECT}, {"tagged-rectangle", EXD_RECT}, {"tagged-process", EXD_RECT}, {"win-pane", EXD_RECT}, {"internal-storage", EXD_RECT}, {"window-pane", EXD_RECT},
    {"sl-rect", EXD_TRAPEZOID_ALT}, {"manual-input", EXD_TRAPEZOID_ALT}, {"sloped-rectangle", EXD_TRAPEZOID_ALT}, {"bow-rect", EXD_STADIUM}, {"stored-data", EXD_STADIUM}, {"bow-tie-rectangle", EXD_STADIUM},
    {"rounded", EXD_ROUND}, {"event", EXD_ROUND}, {"stadium", EXD_STADIUM}, {"pill", EXD_STADIUM}, {"terminal", EXD_STADIUM},
    {"subproc", EXD_SUBROUTINE}, {"subprocess", EXD_SUBROUTINE}, {"subroutine", EXD_SUBROUTINE}, {"fr-rect", EXD_SUBROUTINE}, {"framed-rectangle", EXD_SUBROUTINE},
    {"cyl", EXD_CYLINDER}, {"cylinder", EXD_CYLINDER}, {"database", EXD_CYLINDER}, {"db", EXD_CYLINDER}, {"das", EXD_CYLINDER}, {"h-cyl", EXD_CYLINDER}, {"horizontal-cylinder", EXD_CYLINDER},
    {"direct-access-storage", EXD_CYLINDER}, {"lin-cyl", EXD_CYLINDER}, {"disk", EXD_CYLINDER}, {"lined-cylinder", EXD_CYLINDER}, {"datastore", EXD_CYLINDER}, {"data-store", EXD_CYLINDER},
    {"circle", EXD_ELLIPSE}, {"circ", EXD_ELLIPSE}, {"sm-circ", EXD_ELLIPSE}, {"start", EXD_ELLIPSE}, {"small-circle", EXD_ELLIPSE}, {"f-circ", EXD_ELLIPSE}, {"filled-circle", EXD_ELLIPSE}, {"junction", EXD_ELLIPSE},
    {"cross-circ", EXD_ELLIPSE}, {"summary", EXD_ELLIPSE}, {"crossed-circle", EXD_ELLIPSE},
    {"dbl-circ", EXD_DOUBLE_CIRCLE}, {"double-circle", EXD_DOUBLE_CIRCLE}, {"framed-circle", EXD_DOUBLE_CIRCLE}, {"fr-circ", EXD_DOUBLE_CIRCLE}, {"stop", EXD_DOUBLE_CIRCLE},
    {"diam", EXD_DIAMOND}, {"diamond", EXD_DIAMOND}, {"decision", EXD_DIAMOND}, {"question", EXD_DIAMOND},
    {"hex", EXD_HEXAGON}, {"hexagon", EXD_HEXAGON}, {"prepare", EXD_HEXAGON},
    {"lean-r", EXD_PARALLELOGRAM}, {"lean-right", EXD_PARALLELOGRAM}, {"in-out", EXD_PARALLELOGRAM}, {"lean-l", EXD_PARALLELOGRAM_ALT}, {"lean-left", EXD_PARALLELOGRAM_ALT}, {"out-in", EXD_PARALLELOGRAM_ALT},
    {"trap-b", EXD_TRAPEZOID}, {"priority", EXD_TRAPEZOID}, {"trapezoid", EXD_TRAPEZOID}, {"trapezoid-bottom", EXD_TRAPEZOID},
    {"trap-t", EXD_TRAPEZOID_ALT}, {"manual", EXD_TRAPEZOID_ALT}, {"inv-trapezoid", EXD_TRAPEZOID_ALT}, {"trapezoid-top", EXD_TRAPEZOID_ALT},
    {"odd", EXD_FLAG}, {"flag", EXD_FLAG}, {"paper-tape", EXD_FLAG}, {"curv-trap", EXD_STADIUM}, {"curved-trapezoid", EXD_STADIUM}, {"display", EXD_STADIUM}, {"delay", EXD_STADIUM}, {"half-rounded-rectangle", EXD_STADIUM},
    {"doc", EXD_RECT}, {"document", EXD_RECT}, {"lin-doc", EXD_RECT}, {"lined-document", EXD_RECT}, {"docs", EXD_RECT}, {"documents", EXD_RECT}, {"st-doc", EXD_RECT}, {"stacked-document", EXD_RECT},
    {"tag-doc", EXD_RECT}, {"tagged-document", EXD_RECT}, {"tri", EXD_DIAMOND}, {"extract", EXD_DIAMOND}, {"triangle", EXD_DIAMOND}, {"flip-tri", EXD_DIAMOND}, {"manual-file", EXD_DIAMOND}, {"flipped-triangle", EXD_DIAMOND},
    {"hourglass", EXD_DIAMOND}, {"collate", EXD_DIAMOND}, {"notch-pent", EXD_HEXAGON}, {"loop-limit", EXD_HEXAGON}, {"notched-pentagon", EXD_HEXAGON},
    {"bolt", EXD_RECT}, {"com-link", EXD_RECT}, {"lightning-bolt", EXD_RECT}, {"brace", EXD_RECT}, {"brace-l", EXD_RECT}, {"comment", EXD_RECT}, {"brace-r", EXD_RECT}, {"braces", EXD_RECT},
    {"fork", EXD_RECT}, {"join", EXD_RECT}, {"text", EXD_RECT}, {"icon", EXD_RECT}, {"image", EXD_RECT},
};

/* the value of `key` in an attribute block `{ key: value, key: "value" }` (malloc'ed, quotes taken off), or NULL */
static char *attr_value(const char *s, size_t n, const char *key) {
    size_t p = 0, kl = strlen(key);
    int quote = 0;
    while (p < n) {
        size_t k0;
        while (p < n && (s[p] == ' ' || s[p] == '\t' || s[p] == '\n' || s[p] == '\r' || s[p] == ',' || s[p] == '{')) p++;
        k0 = p;
        while (p < n && s[p] != ':' && s[p] != ',' && s[p] != '}') p++;
        if (p >= n || s[p] != ':') { p++; continue; }
        {
            size_t ke = p, v0, v1;
            while (ke > k0 && (s[ke - 1] == ' ' || s[ke - 1] == '\t')) ke--;
            p++;
            while (p < n && (s[p] == ' ' || s[p] == '\t')) p++;
            v0 = p; quote = 0;
            if (p < n && (s[p] == '"' || s[p] == '\'')) {
                char q = s[p++];
                v0 = p;
                while (p < n && s[p] != q) p++;
                v1 = p;
                if (p < n) p++;
                quote = 1;
            } else {
                while (p < n && s[p] != ',' && s[p] != '}' && s[p] != '\n') p++;
                v1 = p;
                while (v1 > v0 && (s[v1 - 1] == ' ' || s[v1 - 1] == '\t' || s[v1 - 1] == '\r')) v1--;
            }
            if (ke - k0 == kl && !memcmp(s + k0, key, kl)) return quote ? dg_clean_label(s + v0 - 1, v1 - v0 + 2) : dg_strndup(s + v0, v1 - v0);
        }
    }
    return NULL;
}

/* the end of an attribute block that starts at s[p] == '{' (the index after its '}'), or 0 when it is not closed */
static size_t attr_end(const char *s, size_t n, size_t p) {
    int depth = 0;
    char q = 0;
    for (; p < n; p++) {
        if (q) { if (s[p] == q) q = 0; continue; }
        if (s[p] == '"') q = s[p];
        else if (s[p] == '{') depth++;
        else if (s[p] == '}' && --depth == 0) return p + 1;
    }
    return 0;
}

static int is_eid(const FC *c, const char *id, size_t n) {
    int i;
    for (i = 0; i < c->neids; i++) if (strlen(c->eids[i]) == n && !memcmp(c->eids[i], id, n)) return 1;
    for (i = 0; i < c->ns; i++) if (strlen(c->s[i].id) == n && !memcmp(c->s[i].id, id, n)) return 1;   /* a subgraph's own attributes (`one@{ view: collapsed }`) */
    return 0;
}

/* one node reference: id, an optional shape with its text, an optional :::class, an optional @{ shape: ..., label: ... } */
static int parse_node(FC *c, const char *s, size_t n, size_t *pos) {
    size_t p = *pos, st = p;
    int idx;
    size_t k;
    while (p < n && is_id_char((unsigned char)s[p])) p++;
    if (p == st) { dg_fail(c->d, "a node was expected: %.*s", (int)(n - st > 24 ? 24 : n - st), s + st); return -1; }
    idx = node_for(c, s + st, p - st);
    if (idx < 0) return -1;
    {
        int shape;
        char *label = NULL;
        int r = dg_shape_at(c->d, s, n, &p, &shape, &label);
        if (r < 0) return -1;
        if (r > 0) { free(c->n[idx].label); c->n[idx].label = label; c->n[idx].shape = shape; }
    }
    if (n - p >= 3 && !strncmp(s + p, ":::", 3)) {
        size_t c0;
        p += 3; c0 = p;
        while (p < n && (is_id_char((unsigned char)s[p]) || s[p] == '-')) p++;
        dg_add_classes(&c->n[idx].cls, s + c0, p - c0);
    }
    if (n - p >= 2 && s[p] == '@' && s[p + 1] == '{') {
        size_t e = attr_end(s, n, p + 1);
        char *shape, *label;
        if (!e) { dg_fail(c->d, "an @{ ... } is not closed: %.*s", (int)(n - st > 30 ? 30 : n - st), s + st); return -1; }
        shape = attr_value(s + p + 1, e - p - 1, "shape");
        label = attr_value(s + p + 1, e - p - 1, "label");
        if (shape) {
            for (k = 0; k < sizeof named_shapes / sizeof named_shapes[0]; k++) if (!strcmp(shape, named_shapes[k].name)) { c->n[idx].shape = named_shapes[k].shape; break; }
            free(shape);
        }
        if (label) { free(c->n[idx].label); c->n[idx].label = label; }
        p = e;
    }
    if (c->cur_sub >= 0 && c->n[idx].sub < 0) c->n[idx].sub = c->cur_sub;
    *pos = p;
    return idx;
}

static int add_edge(FC *c, int a, int b, int style, int hs, int he, const char *label) {
    FEdge *e;
    if (c->ne >= DG_MAX_NODES * 4) { dg_fail(c->d, "too many links"); return -1; }
    if (c->ne == c->cape) {
        int nc = c->cape ? c->cape * 2 : 16;
        FEdge *t = realloc(c->e, (size_t)nc * sizeof *t);
        if (!t) { dg_fail(c->d, "out of memory"); return -1; }
        c->e = t; c->cape = nc;
    }
    e = &c->e[c->ne++];
    e->a = a; e->b = b; e->style = style; e->hstart = hs; e->hend = he;
    e->label = label && *label ? dg_clean_label(label, strlen(label)) : NULL;
    return 0;
}

static int head_char(const char *s, size_t n, size_t p, int *head) {   /* an arrow head after a link body */
    if (p >= n) return 0;
    if (s[p] == '>') { *head = EXD_H_ARROW; return 1; }
    if ((s[p] == 'o' || s[p] == 'x') && (p + 1 >= n || s[p + 1] == ' ' || s[p + 1] == '|')) { *head = s[p] == 'o' ? EXD_H_CIRCLE : EXD_H_CROSS; return 1; }
    return 0;
}

/* a link; returns 0 on success with its parts, -1 when no link starts here */
static int parse_link(FC *c, const char *s, size_t n, size_t *pos, int *style, int *hs, int *he, char **label) {
    size_t p = *pos, tl0 = 0, tl1 = 0;
    int has_text = 0, h = 0;
    *style = 0; *hs = 0; *he = 0; *label = NULL;
    if (p >= n) return -1;
    {   /* a link's id: `A e1@--> B` */
        size_t q = p;
        while (q < n && is_id_char((unsigned char)s[q])) q++;
        if (q > p && q + 1 < n && s[q] == '@' && s[q + 1] != '{') {
            char **t = realloc(c->eids, (size_t)(c->neids + 1) * sizeof *t);
            if (t) { c->eids = t; t[c->neids] = dg_strndup(s + p, q - p); if (t[c->neids]) c->neids++; }
            p = q + 1;
        }
    }
    if (s[p] == '<') { *hs = EXD_H_ARROW; p++; }
    else if ((s[p] == 'o' || s[p] == 'x') && p + 1 < n && (s[p + 1] == '-' || s[p + 1] == '=')) { *hs = s[p] == 'o' ? EXD_H_CIRCLE : EXD_H_CROSS; p++; }
    if (p + 2 < n + 0 && s[p] == '~' && s[p + 1] == '~' && s[p + 2] == '~') { *style = 3; while (p < n && s[p] == '~') p++; }
    else if (p + 1 < n && s[p] == '=' && s[p + 1] == '=') {
        *style = 2; p += 2;
        if (p < n && s[p] == ' ') {
            size_t q = p;
            while (q + 2 < n + 0 && !(s[q] == '=' && s[q + 1] == '=' && (s[q + 2] == '>' || s[q + 2] == '=' || s[q + 2] == 'o' || s[q + 2] == 'x'))) q++;
            if (q + 2 >= n + 0 + 0 && !(q + 2 < n)) return -1;
            tl0 = p; tl1 = q; has_text = 1; p = q + 2;
            while (p < n && s[p] == '=') p++;
        } else while (p < n && s[p] == '=') p++;
        if (head_char(s, n, p, &h)) { *he = h; p++; }
    } else if (p + 1 < n && s[p] == '-' && s[p + 1] == '.') {
        *style = 1; p += 2;
        if (p < n && s[p] == ' ') {
            size_t q = p;
            while (q + 1 < n && !(s[q] == '.' && s[q + 1] == '-')) q++;
            if (q + 1 >= n) return -1;
            tl0 = p; tl1 = q; has_text = 1; p = q + 2;
        } else {
            while (p < n && s[p] == '.') p++;
            if (p >= n || s[p] != '-') return -1;
            p++;
        }
        if (p < n && s[p] == '>') { *he = EXD_H_ARROW; p++; }
    } else if (p + 1 < n && s[p] == '-' && s[p + 1] == '-') {
        p += 2;
        if (p < n && s[p] == ' ') {
            size_t q = p;
            while (q + 2 < n + 0 && !(s[q] == '-' && s[q + 1] == '-' && (s[q + 2] == '>' || s[q + 2] == '-' || s[q + 2] == 'o' || s[q + 2] == 'x'))) q++;
            if (!(q + 2 < n)) return -1;
            tl0 = p; tl1 = q; has_text = 1; p = q + 2;
            while (p < n && s[p] == '-') p++;
        } else while (p < n && s[p] == '-') p++;
        if (head_char(s, n, p, &h)) { *he = h; p++; }
    } else return -1;
    if (has_text) *label = dg_strndup(s + tl0, tl1 - tl0);
    skip_ws(s, n, &p);
    if (p < n && s[p] == '|') {
        size_t q = p + 1;
        while (q < n && s[q] != '|') q++;
        if (q < n) { free(*label); *label = dg_strndup(s + p + 1, q - p - 1); p = q + 1; }
    }
    *pos = p;
    return 0;
}

static int starts_kw(const char *s, size_t n, const char *kw) {
    size_t l = strlen(kw);
    return n >= l && !strncmp(s, kw, l) && (n == l || s[l] == ' ' || s[l] == '\t');
}

static void do_subgraph(FC *c, const char *s, size_t n) {
    size_t p = 8;
    char *id, *title;
    FSub *sb;
    skip_ws(s, n, &p);
    if (c->ns == c->caps) {
        int nc = c->caps ? c->caps * 2 : 8;
        FSub *t = realloc(c->s, (size_t)nc * sizeof *t);
        if (!t) { dg_fail(c->d, "out of memory"); return; }
        c->s = t; c->caps = nc;
    }
    {   /* `id [title]` or a title of its own */
        size_t q = p;
        while (q < n && is_id_char((unsigned char)s[q])) q++;
        if (q > p && q < n && (s[q] == '[' || (s[q] == ' ' && q + 1 < n && s[q + 1] == '['))) {
            size_t b = q;
            while (b < n && s[b] != '[') b++;
            {
                size_t e = n;
                while (e > b && s[e - 1] != ']') e--;
                id = dg_strndup(s + p, q - p);
                title = e > b + 1 ? dg_clean_label(s + b + 1, e - 1 - (b + 1)) : dg_strndup(id, strlen(id));
            }
        } else {
            title = dg_clean_label(s + p, n - p);
            id = dg_strndup(s + p, n - p);
        }
    }
    sb = &c->s[c->ns++];
    memset(sb, 0, sizeof *sb);
    sb->id = id; sb->title = title; sb->parent = c->cur_sub;
    sb->depth = c->cur_sub >= 0 ? c->s[c->cur_sub].depth + 1 : 0;
    sb->dir = -1;
    c->cur_sub = c->ns - 1;
}

/* nodes joined by & */
static int parse_group(FC *c, const char *s, size_t n, size_t *p, int **grp, int *ng) {
    int cap = 0, idx;
    *grp = NULL; *ng = 0;
    for (;;) {
        skip_ws(s, n, p);
        idx = parse_node(c, s, n, p);
        if (idx < 0) { free(*grp); *grp = NULL; return -1; }
        if (*ng == cap) {
            int *t = realloc(*grp, (size_t)(cap ? cap * 2 : 4) * sizeof(int));
            if (!t) { free(*grp); *grp = NULL; dg_fail(c->d, "out of memory"); return -1; }
            *grp = t; cap = cap ? cap * 2 : 4;
        }
        (*grp)[(*ng)++] = idx;
        skip_ws(s, n, p);
        if (*p < n && s[*p] == '&') { (*p)++; continue; }
        return 0;
    }
}

static int find_sub(FC *c, const char *id, size_t n) {
    int i;
    for (i = 0; i < c->ns; i++) if (strlen(c->s[i].id) == n && !memcmp(c->s[i].id, id, n)) return i;
    return -1;
}

/* `class a,b name`: the class goes to those nodes or subgraphs */
/* `click A href "url"`, `click A "url" "tooltip" _blank`: the node opens the address. `click A callback` and `click A call f()` run scripts: never. */
static void do_click(FC *c, const char *s, size_t n) {
    size_t p = 0, i0, i1, q;
    int idx;
    while (p < n && s[p] == ' ') p++;
    i0 = p;
    while (p < n && s[p] != ' ') p++;
    i1 = p;
    while (p < n && s[p] == ' ') p++;
    if (n - p >= 5 && !strncmp(s + p, "href ", 5)) { p += 5; while (p < n && s[p] == ' ') p++; }
    if (p >= n || s[p] != '"' || i1 == i0) return;
    q = ++p;
    while (q < n && s[q] != '"') q++;
    if (q >= n || q == p || (idx = find_node(c, s + i0, i1 - i0)) < 0) return;
    free(c->n[idx].href);
    c->n[idx].href = dg_strndup(s + p, q - p);
}

static int has_class(const char *list, const char *name) {
    size_t l = strlen(name);
    const char *p = list;
    while (p && *p) {
        const char *e;
        while (*p == ' ') p++;
        e = p;
        while (*e && *e != ' ') e++;
        if ((size_t)(e - p) == l && !strncmp(p, name, l)) return 1;
        p = e;
    }
    return 0;
}

static void do_class(FC *c, const char *s, size_t n) {
    size_t p = 0, ids0, ids1, k;
    while (p < n && s[p] == ' ') p++;
    ids0 = p;
    while (p < n && s[p] != ' ') p++;
    ids1 = p;
    while (p < n && s[p] == ' ') p++;
    if (p >= n) return;
    for (k = ids0; k < ids1; ) {
        size_t e = k;
        int idx;
        while (e < ids1 && s[e] != ',') e++;
        if (e > k) {
            if ((idx = find_sub(c, s + k, e - k)) >= 0) dg_add_classes(&c->s[idx].cls, s + p, n - p);
            else if ((idx = node_for(c, s + k, e - k)) >= 0) dg_add_classes(&c->n[idx].cls, s + p, n - p);
        }
        k = e + 1;
    }
}

/* `style id fill:...` */
static void do_style(FC *c, const char *s, size_t n) {
    size_t p = 0, e;
    int idx;
    while (p < n && s[p] == ' ') p++;
    e = p;
    while (e < n && s[e] != ' ') e++;
    if (e == p) return;
    if ((idx = find_sub(c, s + p, e - p)) >= 0) dg_style_parse(s + e, n - e, &c->s[idx].own);
    else if ((idx = node_for(c, s + p, e - p)) >= 0) dg_style_parse(s + e, n - e, &c->n[idx].own);
}

/* `linkStyle 0,2 stroke:...` or `linkStyle default ...` (a link's number counts every link, in the order written) */
static void do_linkstyle(FC *c, const char *s, size_t n) {
    size_t p = 0, e;
    DgStyle st;
    while (p < n && s[p] == ' ') p++;
    e = p;
    while (e < n && s[e] != ' ') e++;
    memset(&st, 0, sizeof st);
    dg_style_parse(s + e, n - e, &st);
    while (p < e) {
        size_t q = p;
        int idx = -2;
        while (q < e && s[q] != ',') q++;
        if (q - p == 7 && !strncmp(s + p, "default", 7)) idx = -1;
        else if (q > p && s[p] >= '0' && s[p] <= '9') idx = atoi(s + p);
        if (idx >= -1) {
            void *t = realloc(c->ls, (size_t)(c->nls + 1) * sizeof *c->ls);
            if (!t) return;
            c->ls = t;
            c->ls[c->nls].idx = idx; c->ls[c->nls].st = st;
            c->nls++;
        }
        p = q + 1;
    }
}

static DgStyle link_style(const FC *c, int i) {
    DgStyle st;
    int k;
    memset(&st, 0, sizeof st);
    for (k = 0; k < c->nls; k++) if (c->ls[k].idx == -1) dg_style_merge(&st, &c->ls[k].st);
    for (k = 0; k < c->nls; k++) if (c->ls[k].idx == i) dg_style_merge(&st, &c->ls[k].st);
    return st;
}

static void do_statement(FC *c, const char *s, size_t n) {
    size_t p = 0;
    int *prev = NULL, nprev = 0;
    skip_ws(s, n, &p);
    if (p >= n) return;
    s += p; n -= p; p = 0;
    if (starts_kw(s, n, "subgraph")) { do_subgraph(c, s, n); return; }
    if (n == 3 && !strncmp(s, "end", 3)) { if (c->cur_sub >= 0) c->cur_sub = c->s[c->cur_sub].parent; return; }
    if (starts_kw(s, n, "classDef")) { dg_classdef(&c->cls, s + 8, n - 8); return; }
    if (starts_kw(s, n, "class")) { do_class(c, s + 5, n - 5); return; }
    if (starts_kw(s, n, "style")) { do_style(c, s + 5, n - 5); return; }
    if (starts_kw(s, n, "linkStyle")) { do_linkstyle(c, s + 9, n - 9); return; }
    if (starts_kw(s, n, "click")) { do_click(c, s + 5, n - 5); return; }
    if (starts_kw(s, n, "direction")) {   /* inside a subgraph: its own direction (kept only while no link crosses its edge, as in Mermaid) */
        size_t q = 9;
        while (q < n && s[q] == ' ') q++;
        if (c->cur_sub >= 0 && n - q >= 2) {
            int dir = !strncmp(s + q, "TB", 2) || !strncmp(s + q, "TD", 2) ? 0 : !strncmp(s + q, "BT", 2) ? 1 : !strncmp(s + q, "LR", 2) ? 2 : !strncmp(s + q, "RL", 2) ? 3 : -1;
            c->s[c->cur_sub].dir = dir;
        }
        return;
    }
    if (starts_kw(s, n, "accTitle") || starts_kw(s, n, "accDescr") || starts_kw(s, n, "title")) return;
    {   /* `e1@{ animate: true }`: the attributes of a link or a subgraph, not a node */
        size_t q = 0;
        while (q < n && is_id_char((unsigned char)s[q])) q++;
        if (q > 0 && q + 1 < n && s[q] == '@' && s[q + 1] == '{' && is_eid(c, s, q)) return;
    }
    if (parse_group(c, s, n, &p, &prev, &nprev)) return;
    for (;;) {
        int style, hs, he, *grp, ng, i, j;
        char *label;
        skip_ws(s, n, &p);
        if (p >= n) break;
        if (parse_link(c, s, n, &p, &style, &hs, &he, &label)) { dg_fail(c->d, "a link was expected: %.*s", (int)(n - p > 24 ? 24 : n - p), s + p); break; }
        skip_ws(s, n, &p);
        if (parse_group(c, s, n, &p, &grp, &ng)) { free(label); break; }
        for (i = 0; i < nprev && !c->d->has_err; i++) for (j = 0; j < ng && !c->d->has_err; j++) add_edge(c, prev[i], grp[j], style, hs, he, label);
        free(label);
        free(prev);
        prev = grp; nprev = ng;
    }
    free(prev);
}

/* where a ray from the centre of a node towards (tx, ty) leaves its outline */
static void clip(const FNode *nd, float cx, float cy, float tx, float ty, float *ox, float *oy) {
    float dx = tx - cx, dy = ty - cy, hw = nd->w / 2.0f, hh = nd->h / 2.0f, t;
    if (dx == 0 && dy == 0) { *ox = cx; *oy = cy; return; }
    switch (nd->shape) {
    case EXD_ELLIPSE: case EXD_DOUBLE_CIRCLE: t = 1.0f / sqrtf(dx * dx / (hw * hw) + dy * dy / (hh * hh)); break;
    case EXD_DIAMOND: t = 1.0f / (fabsf(dx) / hw + fabsf(dy) / hh); break;
    default: { float a = fabsf(dx) / hw, b = fabsf(dy) / hh; t = 1.0f / (a > b ? a : b); break; }
    }
    *ox = cx + dx * t; *oy = cy + dy * t;
}

/* the y of the middle of the first line of a text centred on cy */
static float first_line_y(float cy, const char *s, float size) {
    int lines = 1;
    for (; *s; s++) if (*s == '\n') lines++;
    return cy - (float)(lines - 1) * dg_line_height() * size / 2.0f;
}

static void size_node(FC *c, FNode *nd) {
    dg_shape_size(c->d, nd->shape, nd->label ? nd->label : nd->id, &nd->w, &nd->h);
}

void dg_shape_size(ExDiagram *d, int shape, const char *lab, float *wo, float *ho) {
    float tw, th, w, h;
    dg_text_size(d, lab, strlen(lab), 1.0f, &tw, &th);
    w = tw + 1.6f; h = th + 1.0f;
    switch (shape) {
    case EXD_DIAMOND: w = 1.6f * tw + 1.8f; h = 1.6f * th + 1.2f; break;
    case EXD_ELLIPSE: case EXD_DOUBLE_CIRCLE: { float r = (tw + 1.2f > th + 1.4f ? tw + 1.2f : th + 1.4f); w = r; h = r; if (shape == EXD_DOUBLE_CIRCLE) { w += 0.6f; h += 0.6f; } break; }
    case EXD_STADIUM: w += th * 0.7f; break;
    case EXD_HEXAGON: case EXD_PARALLELOGRAM: case EXD_PARALLELOGRAM_ALT: case EXD_TRAPEZOID: case EXD_TRAPEZOID_ALT: w += 1.4f; break;
    case EXD_CYLINDER: h += 1.0f; break;
    case EXD_SUBROUTINE: w += 0.8f; break;
    case EXD_FLAG: w += 1.0f; break;
    default: break;
    }
    if (w < 2.6f) w = 2.6f;
    if (h < 1.9f) h = 1.9f;
    *wo = w; *ho = h;
}

static void free_all(FC *c) {
    int i;
    for (i = 0; i < c->nn; i++) { free(c->n[i].id); free(c->n[i].label); free(c->n[i].cls); free(c->n[i].href); }
    for (i = 0; i < c->ne; i++) free(c->e[i].label);
    for (i = 0; i < c->ns; i++) { free(c->s[i].id); free(c->s[i].title); free(c->s[i].cls); }
    dg_classes_free(&c->cls);
    free(c->ls);
    for (i = 0; i < c->neids; i++) free(c->eids[i]);
    free(c->n); free(c->e); free(c->s); free(c->eids);
}

/* are the brackets and quotes of a statement closed? */
static int balanced(const char *s, size_t n) {
    size_t i;
    int depth = 0, quote = 0;
    for (i = 0; i < n; i++) {
        if (s[i] == '"') quote = !quote;
        else if (!quote) { if (s[i] == '[' || s[i] == '(' || s[i] == '{') depth++; else if (s[i] == ']' || s[i] == ')' || s[i] == '}') depth--; }
    }
    return depth <= 0 && !quote;
}

/* ---- the layout, a block for each subgraph ---- */
typedef struct Route { float *pts; int npts; float lx, ly; int owner; float pa[2], pb[2]; int pa_sub, pb_sub; } Route;
/* owner: the subgraph whose layout made it (-1 the chart, -2 none); pa, pb: where it leaves the outermost block round its start and its end (the
 * anchor in that block's layout, *_sub the block; -1 none) */
typedef struct Lay { float *nx, *ny; Route *r; } Lay;
#define ANCHOR (INT_MIN / 2)

static void free_layout(FC *c, Lay *L) {
    int i;
    if (L->r) for (i = 0; i < c->ne; i++) free(L->r[i].pts);
    free(L->r); free(L->nx); free(L->ny);
    memset(L, 0, sizeof *L);
}
/* whether subgraph s is anc or inside it (-1 is the chart, which holds everything) */
static int sub_within(const FC *c, int s, int anc) {
    int guard = 0;
    if (anc < 0) return 1;
    while (s >= 0 && guard++ <= c->ns) { if (s == anc) return 1; s = c->s[s].parent; }
    return 0;
}
/* what stands for subgraph s's node i in the layout of subgraph `level`: -1 - k for the child subgraph k that holds it, i itself, or INT_MIN if
 * the node is not inside `level` */
static int rep_of(const FC *c, int i, int level) {
    int s = c->n[i].sub, prev = -1, guard = 0;
    while (s != level && guard++ <= c->ns) { if (s < 0) return INT_MIN; prev = s; s = c->s[s].parent; }
    if (s != level) return INT_MIN;
    return prev < 0 ? i : -1 - prev;
}
static void move_inside(FC *c, Lay *L, int k, float dx, float dy) {   /* moves everything subgraph k holds */
    int i, j;
    for (i = 0; i < c->nn; i++) if (c->n[i].sub >= 0 && sub_within(c, c->n[i].sub, k)) { L->nx[i] += dx; L->ny[i] += dy; }
    for (i = 0; i < c->ns; i++) if (sub_within(c, i, k) && c->s[i].has) { c->s[i].x0 += dx; c->s[i].x1 += dx; c->s[i].y0 += dy; c->s[i].y1 += dy; }
    for (i = 0; i < c->ne; i++) {
        Route *r = &L->r[i];
        if (r->owner >= 0 && sub_within(c, r->owner, k)) {
            for (j = 0; j < r->npts; j++) { r->pts[2 * j] += dx; r->pts[2 * j + 1] += dy; }
            r->lx += dx; r->ly += dy;
        }
        if (r->pa_sub >= 0 && sub_within(c, r->pa_sub, k)) { r->pa[0] += dx; r->pa[1] += dy; }
        if (r->pb_sub >= 0 && sub_within(c, r->pb_sub, k)) { r->pb[0] += dx; r->pb[1] += dy; }
    }
}
static void grow(float *bx0, float *by0, float *bx1, float *by1, int *any, float x0, float y0, float x1, float y1) {
    if (!*any) { *bx0 = x0; *by0 = y0; *bx1 = x1; *by1 = y1; *any = 1; return; }
    if (x0 < *bx0) *bx0 = x0;
    if (y0 < *by0) *by0 = y0;
    if (x1 > *bx1) *bx1 = x1;
    if (y1 > *by1) *by1 = y1;
}
/* Where a link from node (x, y) inside block sb towards (tx, ty) outside it crosses the block's edge: straight out along the side that faces the target.
 * Writes the point and returns 2 (floats written), or 0 when the target is inside the block's span. */
static int border_point(const FSub *sb, float x, float y, float tx, float ty, float *out) {
    if (tx > sb->x1) { out[0] = sb->x1; out[1] = y; return 2; }
    if (tx < sb->x0) { out[0] = sb->x0; out[1] = y; return 2; }
    if (ty > sb->y1) { out[0] = x; out[1] = sb->y1; return 2; }
    if (ty < sb->y0) { out[0] = x; out[1] = sb->y0; return 2; }
    return 0;
}

/* whether an anchor at (ax, ay) is on the side of node (x, y) that the route outside, at (tx, ty), comes from (a link the outer layout turned round
 * to break a cycle comes from the other side: it leaves straight out instead) */
static int faces(float x, float y, float ax, float ay, float tx, float ty) { return (ax - x) * (tx - x) + (ay - y) * (ty - y) > 0; }

/* Lays out what subgraph `level` (-1: the chart) holds, in its own coordinates; returns the box around it in *b* (for a subgraph, its drawn box). */
static int layout_level(FC *c, Lay *L, int level, int dir, int depth, float *bx0, float *by0, float *bx1, float *by1) {
    LgGraph g;
    int *member = NULL, nm = 0, i, k, rc = -1, any = 0, *slot = NULL, *eidx = NULL, ne = 0;
    memset(&g, 0, sizeof g);
    *bx0 = *by0 = *bx1 = *by1 = 0;
    if (depth > 64) return -1;
    member = malloc((size_t)(c->nn + c->ns + c->ne + 1) * sizeof(int));   /* node i, -1 - k for subgraph k, or ANCHOR - j for link j's anchor */
    slot = malloc((size_t)(c->nn + c->ns + 1) * sizeof(int));     /* slot[i] for node i, slot[c->nn + k] for subgraph k: its index in the layout */
    eidx = malloc((size_t)(2 * c->ne + 1) * sizeof(int));
    if (!member || !slot || !eidx) goto done;
    for (i = 0; i < c->nn + c->ns; i++) slot[i] = -1;
    for (k = 0; k < c->ns; k++) if (c->s[k].parent == level) {   /* the subgraphs inside, each a block */
        int kd = c->s[k].dir, j, crosses = 0;
        float x0, y0, x1, y1;
        int has_node = 0;
        for (j = 0; j < c->nn; j++) if (c->n[j].sub >= 0 && sub_within(c, c->n[j].sub, k)) { has_node = 1; break; }
        if (!has_node) continue;
        for (j = 0; j < c->ne && kd >= 0; j++) {
            int ia = c->n[c->e[j].a].sub >= 0 && sub_within(c, c->n[c->e[j].a].sub, k), ib = c->n[c->e[j].b].sub >= 0 && sub_within(c, c->n[c->e[j].b].sub, k);
            if (ia != ib) crosses = 1;
        }
        if (layout_level(c, L, k, kd >= 0 && !crosses ? kd : dir, depth + 1, &x0, &y0, &x1, &y1)) goto done;
        slot[c->nn + k] = nm; member[nm++] = -1 - k;
    }
    for (i = 0; i < c->nn; i++) if (c->n[i].sub == level) { slot[i] = nm; member[nm++] = i; }
    if (nm == 0) { rc = 0; goto done; }
    if (level >= 0) {   /* a link that crosses this block's edge gets an anchor inside it, before (a link coming in) or after (going out) its node */
        int real = nm;
        for (i = 0; i < c->ne; i++) {
            int ia = c->n[c->e[i].a].sub >= 0 && sub_within(c, c->n[c->e[i].a].sub, level), ib = c->n[c->e[i].b].sub >= 0 && sub_within(c, c->n[c->e[i].b].sub, level);
            if (ia != ib && c->e[i].style != 3) member[nm++] = ANCHOR - i;
        }
        (void)real;
    }
    g.nn = nm; g.dir = dir; g.nodesep = 1.6f; g.ranksep = 1.9f;
    g.nodes = calloc((size_t)nm, sizeof *g.nodes);
    g.edges = calloc((size_t)(2 * c->ne + 1), sizeof *g.edges);
    if (!g.nodes || !g.edges) goto done;
    for (k = 0; k < nm; k++) {
        if (member[k] >= 0) { g.nodes[k].w = c->n[member[k]].w; g.nodes[k].h = c->n[member[k]].h; }
        else if (member[k] <= ANCHOR) { g.nodes[k].w = 0.2f; g.nodes[k].h = 0.2f; }
        else { const FSub *sb = &c->s[-1 - member[k]]; g.nodes[k].w = sb->x1 - sb->x0; g.nodes[k].h = sb->y1 - sb->y0; }
    }
    for (i = 0; i < c->ne; i++) {   /* the links between two different members of this level */
        int ra = rep_of(c, c->e[i].a, level), rb = rep_of(c, c->e[i].b, level), sa, sb2;
        if (ra == INT_MIN || rb == INT_MIN || ra == rb) continue;
        sa = ra >= 0 ? slot[ra] : slot[c->nn + (-1 - ra)];
        sb2 = rb >= 0 ? slot[rb] : slot[c->nn + (-1 - rb)];
        if (sa < 0 || sb2 < 0) continue;
        g.edges[ne].a = sa; g.edges[ne].b = sb2; g.edges[ne].minlen = 1;
        if (c->e[i].label) { float tw, th; dg_text_size(c->d, c->e[i].label, strlen(c->e[i].label), 0.9f, &tw, &th); g.edges[ne].lw = tw + 0.6f; g.edges[ne].lh = th + 0.3f; }
        eidx[ne++] = i;
    }
    for (k = 0; k < nm; k++) if (member[k] <= ANCHOR) {   /* the anchors' links: from the anchor to the node inside (or back) */
        int j = ANCHOR - member[k], ia = c->n[c->e[j].a].sub >= 0 && sub_within(c, c->n[c->e[j].a].sub, level);
        int inner = ia ? c->e[j].a : c->e[j].b, r = rep_of(c, inner, level), sr = r >= 0 ? slot[r] : (r == INT_MIN ? -1 : slot[c->nn + (-1 - r)]);
        if (sr < 0) continue;
        g.edges[ne].a = ia ? sr : k; g.edges[ne].b = ia ? k : sr; g.edges[ne].minlen = 1;
        eidx[ne++] = -1;
    }
    g.ne = ne;
    if (lg_layout(&g)) goto done;
    for (k = 0; k < nm; k++) {
        float x = g.nodes[k].x, y = g.nodes[k].y;
        if (member[k] >= 0) { L->nx[member[k]] = x; L->ny[member[k]] = y; grow(bx0, by0, bx1, by1, &any, x - g.nodes[k].w / 2.0f, y - g.nodes[k].h / 2.0f, x + g.nodes[k].w / 2.0f, y + g.nodes[k].h / 2.0f); }
        else if (member[k] <= ANCHOR) {
            int j = ANCHOR - member[k], ia = c->n[c->e[j].a].sub >= 0 && sub_within(c, c->n[c->e[j].a].sub, level);
            Route *r = &L->r[j];
            if (ia) { r->pa[0] = x; r->pa[1] = y; r->pa_sub = level; } else { r->pb[0] = x; r->pb[1] = y; r->pb_sub = level; }
            grow(bx0, by0, bx1, by1, &any, x, y, x, y);
        }
        else {
            FSub *sb = &c->s[-1 - member[k]];
            move_inside(c, L, -1 - member[k], x - (sb->x0 + sb->x1) / 2.0f, y - (sb->y0 + sb->y1) / 2.0f);
            grow(bx0, by0, bx1, by1, &any, sb->x0, sb->y0, sb->x1, sb->y1);
        }
    }
    for (k = 0; k < ne; k++) {
        Route *r;
        if (eidx[k] < 0) continue;   /* an anchor's link */
        r = &L->r[eidx[k]];
        free(r->pts);
        r->pts = g.edges[k].pts; r->npts = g.edges[k].npts; g.edges[k].pts = NULL; g.edges[k].npts = 0;
        r->lx = g.edges[k].lx; r->ly = g.edges[k].ly; r->owner = level;
        if (c->e[eidx[k]].label) grow(bx0, by0, bx1, by1, &any, r->lx - g.edges[k].lw / 2.0f, r->ly - g.edges[k].lh / 2.0f, r->lx + g.edges[k].lw / 2.0f, r->ly + g.edges[k].lh / 2.0f);
    }
    if (level >= 0) {   /* this subgraph's box: room at the sides, its title above, and as wide as the title */
        FSub *sb = &c->s[level];
        float tw, th;
        dg_text_size(c->d, sb->title, strlen(sb->title), 1.0f, &tw, &th);
        sb->x0 = *bx0 - 1.0f; sb->x1 = *bx1 + 1.0f; sb->y0 = *by0 - 2.0f; sb->y1 = *by1 + 1.0f;
        if (sb->x1 - sb->x0 < tw + 2.0f) { float more = tw + 2.0f - (sb->x1 - sb->x0); sb->x0 -= more / 2.0f; sb->x1 += more / 2.0f; }
        sb->has = 1;
        *bx0 = sb->x0; *by0 = sb->y0; *bx1 = sb->x1; *by1 = sb->y1;
    }
    rc = 0;
done:
    lg_free(&g);
    free(g.nodes); free(g.edges); free(member); free(slot); free(eidx);
    return rc;
}

int dg_flowchart(ExDiagram *d, DgLines *L, const char *first, size_t flen) {
    FC c;
    Lay lay;
    const char *line;
    size_t ln, p = 0;
    int i;
    memset(&c, 0, sizeof c);
    memset(&lay, 0, sizeof lay);
    c.d = d; c.cur_sub = -1;
    while (p < flen && first[p] != ' ' && first[p] != '\t' && first[p] != ';') p++;     /* flowchart | graph */
    skip_ws(first, flen, &p);
    if (p < flen) {
        size_t q = p;
        while (q < flen && first[q] != ' ' && first[q] != ';') q++;
        if (q - p == 2 && (!strncmp(first + p, "TD", 2) || !strncmp(first + p, "TB", 2))) c.dir = 0;
        else if (q - p == 2 && !strncmp(first + p, "BT", 2)) c.dir = 1;
        else if (q - p == 2 && !strncmp(first + p, "LR", 2)) c.dir = 2;
        else if (q - p == 2 && !strncmp(first + p, "RL", 2)) c.dir = 3;
        else if (q - p == 2 && !strncmp(first + p, "V ", 2)) c.dir = 0;
        else if (q > p) { dg_fail(d, "unknown direction: %.*s", (int)(q - p > 12 ? 12 : q - p), first + p); free_all(&c); return -1; }
    }
    {   /* statements after a ; on the type line */
        size_t semi = 0;
        while (semi < flen && first[semi] != ';') semi++;
        if (semi < flen) {
            size_t a2 = semi + 1;
            line = first; ln = flen;
            while (a2 <= ln && !d->has_err) {
                size_t b2 = a2;
                int depth = 0, quote = 0;
                while (b2 < ln) {
                    if (line[b2] == '"') quote = !quote;
                    else if (!quote) { if (line[b2] == '[' || line[b2] == '(' || line[b2] == '{') depth++; else if (line[b2] == ']' || line[b2] == ')' || line[b2] == '}') depth--; else if (line[b2] == ';' && depth <= 0) break; }
                    b2++;
                }
                do_statement(&c, line + a2, b2 - a2);
                a2 = b2 + 1;
            }
        }
    }
    while (!d->has_err && dg_next_line(L, &line, &ln)) {
        size_t a = 0;
        if (!balanced(line, ln)) {   /* a label or an @{ } written over several lines: the statement goes on in the next lines (at most 60) */
            DgLines save = *L;
            const char *l2;
            size_t n2, tries = 0, ext = ln;
            while (tries++ < 60 && dg_next_line(L, &l2, &n2)) { ext = (size_t)(l2 + n2 - line); if (balanced(line, ext)) break; }
            if (balanced(line, ext)) ln = ext; else *L = save;
        }
        for (a = 0; a <= ln && !d->has_err; ) {   /* statements are separated by ; outside quotes and brackets */
            size_t b = a;
            int depth = 0, quote = 0;
            while (b < ln) {
                if (line[b] == '"') quote = !quote;
                else if (!quote) { if (line[b] == '[' || line[b] == '(' || line[b] == '{') depth++; else if (line[b] == ']' || line[b] == ')' || line[b] == '}') depth--; else if (line[b] == ';' && depth <= 0) break; }
                b++;
            }
            do_statement(&c, line + a, b - a);
            a = b + 1;
        }
    }
    if (d->has_err) { free_all(&c); return -1; }
    if (c.nn == 0) { d->w = d->h = 2.0f; free_all(&c); return 0; }
    /* sizes and the layout: every subgraph is laid out on its own and then placed as one block in the graph around it (Mermaid's renderer does the
     * same), so a subgraph's box never covers a node outside it */
    for (i = 0; i < c.nn; i++) size_node(&c, &c.n[i]);
    lay.nx = calloc((size_t)c.nn, sizeof(float)); lay.ny = calloc((size_t)c.nn, sizeof(float));
    lay.r = calloc((size_t)(c.ne ? c.ne : 1), sizeof *lay.r);
    if (!lay.nx || !lay.ny || !lay.r) { dg_fail(d, "out of memory"); free_layout(&c, &lay); free_all(&c); return -1; }
    for (i = 0; i < c.ne; i++) { lay.r[i].owner = -2; lay.r[i].pa_sub = lay.r[i].pb_sub = -1; }
    for (i = 0; i < c.ns; i++) c.s[i].has = 0;
    {
        float bx0, by0, bx1, by1;
        if (layout_level(&c, &lay, -1, c.dir, 0, &bx0, &by0, &bx1, &by1)) { dg_fail(d, "the diagram is too large to lay out"); free_layout(&c, &lay); free_all(&c); return -1; }
    }
    /* items, in drawing order: subgraph boxes (outer first), links, nodes, link labels */
    {
        int depth, k;
        for (depth = 0; depth <= 8; depth++)
            for (k = 0; k < c.ns; k++) {
                FSub *sb = &c.s[k];
                if (sb->depth != depth || !sb->has) continue;
                size_t bi = d->n, ti;
                DgStyle st = dg_style_of(&c.cls, sb->cls, &sb->own);
                dg_box(d, EXD_ROUND, sb->x0, sb->y0, sb->x1 - sb->x0, sb->y1 - sb->y0, EXD_C_PANEL, EXD_C_NODE_STROKE);
                ti = d->n;
                dg_label(d, sb->x0 + 0.8f, sb->y0 + 1.0f, sb->title, strlen(sb->title), 1, 1.0f, EXD_C_TEXT, 1);
                if (d->n == ti + 1 && ti == bi + 1) dg_style_box(d, &d->items[bi], &d->items[ti], &st);
            }
    }
    for (i = 0; i < c.ne; i++) {
        const Route *le = &lay.r[i];
        const FEdge *fe = &c.e[i];
        float *pts;
        int np, k;
        ExDItem *it;
        if (fe->style == 3) continue;
        if (fe->a == fe->b) {   /* a link from a node to itself: a loop on its right */
            const FNode *nd = &c.n[fe->a];
            float cx = lay.nx[fe->a], cy = lay.ny[fe->a], hw = nd->w / 2.0f, q[8];
            q[0] = cx + hw; q[1] = cy - nd->h * 0.25f; q[2] = cx + hw + 1.0f; q[3] = q[1]; q[4] = q[2]; q[5] = cy + nd->h * 0.25f; q[6] = cx + hw; q[7] = q[5];
            it = dg_line(d, q, 4, EXD_C_LINE, fe->style == 1, fe->hstart, fe->hend ? fe->hend : EXD_H_NONE);
            if (it && fe->style == 2) it->width = 0.2f;
            if (it) { DgStyle st = link_style(&c, i); dg_style_line(d, it, &st); }
            continue;
        }
        np = le->npts;
        if (np < 2) continue;
        pts = malloc((size_t)np * 2 * sizeof(float));
        if (!pts) continue;
        memcpy(pts, le->pts, (size_t)np * 2 * sizeof(float));
        {   /* a route laid out between blocks ends at the block: it leaves the block straight out of the node's side, then goes on to the node */
            float *q = malloc((size_t)(np + 4) * 2 * sizeof(float));
            int ra = rep_of(&c, fe->a, le->owner), rb = rep_of(&c, fe->b, le->owner), m = 0, j;
            if (!q) { free(pts); continue; }
            q[m++] = lay.nx[fe->a]; q[m++] = lay.ny[fe->a];
            if (ra < 0 && ra != INT_MIN) {
                float sx = lay.nx[fe->a], sy = lay.ny[fe->a];
                if (le->pa_sub == -1 - ra && faces(sx, sy, le->pa[0], le->pa[1], pts[2], pts[3])) { sx = le->pa[0]; sy = le->pa[1]; q[m++] = sx; q[m++] = sy; }
                m += border_point(&c.s[-1 - ra], sx, sy, pts[2], pts[3], q + m);
            }
            for (j = 1; j < np - 1; j++) { q[m++] = pts[2 * j]; q[m++] = pts[2 * j + 1]; }
            if (rb < 0 && rb != INT_MIN) {
                float sx = lay.nx[fe->b], sy = lay.ny[fe->b], t[2];
                int got, use = le->pb_sub == -1 - rb && faces(sx, sy, le->pb[0], le->pb[1], pts[2 * (np - 2)], pts[2 * (np - 2) + 1]);
                if (use) { sx = le->pb[0]; sy = le->pb[1]; }
                got = border_point(&c.s[-1 - rb], sx, sy, pts[2 * (np - 2)], pts[2 * (np - 2) + 1], t);
                if (got) { q[m++] = t[0]; q[m++] = t[1]; }
                if (use) { q[m++] = sx; q[m++] = sy; }
            }
            q[m++] = lay.nx[fe->b]; q[m++] = lay.ny[fe->b];
            free(pts); pts = q; np = m / 2;
        }
        clip(&c.n[fe->a], pts[0], pts[1], pts[2], pts[3], &pts[0], &pts[1]);
        clip(&c.n[fe->b], pts[2 * (np - 1)], pts[2 * (np - 1) + 1], pts[2 * (np - 2)], pts[2 * (np - 2) + 1], &pts[2 * (np - 1)], &pts[2 * (np - 1) + 1]);
        (void)k;
        {
            int nc = 0;
            float *cv = dg_basis(pts, np, &nc);   /* Mermaid's default curve */
            if (cv) { free(pts); pts = cv; np = nc; }
        }
        it = dg_line(d, pts, (size_t)np, EXD_C_LINE, fe->style == 1 ? 1 : 0, fe->hstart, fe->hend);
        if (it && fe->style == 2) it->width = 0.2f;
        if (it) { DgStyle st = link_style(&c, i); dg_style_line(d, it, &st); }
        free(pts);
    }
    for (i = 0; i < c.nn; i++) {
        const FNode *nd = &c.n[i];
        const char *lab = nd->label ? nd->label : nd->id;
        size_t bi = d->n, ti;
        DgStyle st = dg_style_of(&c.cls, nd->cls, &nd->own);
        dg_box(d, nd->shape, lay.nx[i] - nd->w / 2.0f, lay.ny[i] - nd->h / 2.0f, nd->w, nd->h, EXD_C_NODE_FILL, EXD_C_NODE_STROKE);
        ti = d->n;
        dg_label(d, lay.nx[i], first_line_y(lay.ny[i] + (nd->shape == EXD_CYLINDER ? 0.3f : 0.0f), lab, 1.0f), lab, strlen(lab), 0, 1.0f, EXD_C_TEXT, 0);
        if (d->n == ti + 1 && ti == bi + 1) {
            int internal = has_class(nd->cls, "internal-link");   /* Obsidian: the node's text names a note */
            if ((internal || nd->href) && d->items[ti].stroke == EXD_C_TEXT && !(st.has & DGS_COLOR)) d->items[ti].stroke = EXD_C_LINK;
            dg_style_box(d, &d->items[bi], &d->items[ti], &st);
            if (internal) { const char *nm = lab + ((unsigned char)lab[0] >= 1 && (unsigned char)lab[0] <= 3); dg_add_link(d, bi, nm, strlen(nm), 0); }   /* not the style byte of a <b> label */
            else if (nd->href) dg_add_link(d, bi, nd->href, strlen(nd->href), strstr(nd->href, "://") || !strncmp(nd->href, "mailto:", 7));   /* no scheme: a note */
        }
    }
    for (i = 0; i < c.ne; i++) {
        const FEdge *fe = &c.e[i];
        const Route *le = &lay.r[i];
        float tw, th;
        if (!fe->label || fe->style == 3 || fe->a == fe->b || le->npts < 2) continue;
        dg_text_size(d, fe->label, strlen(fe->label), 0.9f, &tw, &th);
        dg_box(d, EXD_RECT, le->lx - tw / 2.0f - 0.2f, le->ly - th / 2.0f - 0.1f, tw + 0.4f, th + 0.2f, EXD_C_LABEL_BG, 0);
        dg_label(d, le->lx, first_line_y(le->ly, fe->label, 0.9f), fe->label, strlen(fe->label), 0, 0.9f, EXD_C_MUTED, 0);
    }
    free_layout(&c, &lay);
    free_all(&c);
    dg_finalize(d, 0.8f);
    return 0;
}
