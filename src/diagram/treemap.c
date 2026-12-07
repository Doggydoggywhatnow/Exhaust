/* Mermaid treemaps (2026-12-07): `treemap-beta` (or `treemap`), then an indented tree of `"Section"` lines and `"Leaf": value` lines, either with
 * `:::class`; `classDef`. The config key `treemap.valueFormat` takes the d3-format forms Mermaid's examples use (`,` thousands, `$` in front,
 * `.1f`, `.1%`, `%`); the default is `,`. A section's size is the sum of its leaves; boxes are cut by d3's squarified layout (as near square as the
 * sizes allow); a section has its name on a strip at the top and its children inside; a leaf has its name and value in its middle, in the color of
 * its top section. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "diagram_internal.h"

#define TM_MAX 2000

typedef struct TNode { char *name, *cls; double v; int parent, depth, leaf, color; float x, y, w, h; } TNode;
typedef struct TC { ExDiagram *d; TNode *n; int nn; DgClasses cls; char fmt_prefix[8], fmt_suffix[8]; int fmt_comma, fmt_dec, fmt_pct; } TC;

static void read_format(TC *c, const char *f) {   /* [$][0][width][,][.N][f|%] (d3-format) */
    c->fmt_comma = 0; c->fmt_dec = -1; c->fmt_pct = 0; c->fmt_prefix[0] = 0; c->fmt_suffix[0] = 0;
    if (*f == '$') { strcpy(c->fmt_prefix, "$"); f++; }
    while (*f >= '0' && *f <= '9') f++;   /* zero fill and width: not used */
    if (*f == ',') { c->fmt_comma = 1; f++; }
    if (*f == '.') { f++; c->fmt_dec = 0; while (*f >= '0' && *f <= '9') c->fmt_dec = c->fmt_dec * 10 + (*f++ - '0'); if (c->fmt_dec > 10) c->fmt_dec = 10; }
    if (*f == '%') { c->fmt_pct = 1; strcpy(c->fmt_suffix, "%"); if (c->fmt_dec < 0) c->fmt_dec = 0; }
    else if (*f == 'f' && c->fmt_dec < 0) c->fmt_dec = 6;
}

static void fmt_value(const TC *c, double v, char *out, size_t cap) {
    char num[64], grouped[96];
    size_t i, k = 0, intlen;
    if (c->fmt_pct) v *= 100.0;
    if (c->fmt_dec >= 0) snprintf(num, sizeof num, "%.*f", c->fmt_dec, v);
    else { snprintf(num, sizeof num, "%.6f", v); { size_t l = strlen(num); while (l && num[l - 1] == '0') num[--l] = 0; if (l && num[l - 1] == '.') num[--l] = 0; } }
    for (intlen = 0; num[intlen] && num[intlen] != '.'; intlen++) {}
    for (i = 0; num[i]; i++) {
        size_t digits = intlen - (num[0] == '-' ? 1 : 0), pos = i - (num[0] == '-' ? 1 : 0);
        if (c->fmt_comma && i < intlen && !(num[0] == '-' && i == 0) && pos > 0 && (digits - pos) % 3 == 0 && k + 1 < sizeof grouped) grouped[k++] = ',';
        if (k + 1 < sizeof grouped) grouped[k++] = num[i];
    }
    grouped[k] = 0;
    snprintf(out, cap, "%s%s%s", c->fmt_prefix, grouped, c->fmt_suffix);
}

/* d3's squarify: lays the children kids[0..m) (sorted by value, largest first) out in the rectangle, row by row along its shorter side */
static void squarify(TNode *n, const int *kids, int m, float x, float y, float w, float h) {
    double total = 0;
    int i = 0;
    for (i = 0; i < m; i++) total += n[kids[i]].v;
    i = 0;
    while (i < m && total > 0 && w > 0 && h > 0) {
        float side = w < h ? w : h;
        double area_scale = (double)w * h / total, row = 0, best = 1e30;
        int j = i, k;
        while (j < m) {   /* grow the row while the worst aspect ratio gets better */
            double s = row + n[kids[j]].v * area_scale, mn = 1e30, mx = 0, worst;
            for (k = i; k <= j; k++) { double a = n[kids[k]].v * area_scale; if (a < mn) mn = a; if (a > mx) mx = a; }
            worst = s > 0 ? fmax((double)side * side * mx / (s * s), (s * s) / ((double)side * side * (mn > 0 ? mn : 1e-9))) : 1e30;
            if (j > i && worst > best) break;
            best = worst; row = s; j++;
        }
        {
            float thick = (float)(row / side), pos = 0;
            for (k = i; k < j; k++) {
                float len = row > 0 ? (float)(n[kids[k]].v * area_scale / row) * side : 0;
                if (w < h) { n[kids[k]].x = x + pos; n[kids[k]].y = y; n[kids[k]].w = len; n[kids[k]].h = thick; }
                else { n[kids[k]].x = x; n[kids[k]].y = y + pos; n[kids[k]].w = thick; n[kids[k]].h = len; }
                pos += len;
            }
            if (w < h) { y += thick; h -= thick; } else { x += thick; w -= thick; }
            total -= row / area_scale;
        }
        i = j;
    }
}

static void lay_children(TC *c, int parent, float x, float y, float w, float h) {
    int *kids = malloc((size_t)c->nn * sizeof *kids), m = 0, i, j;
    if (!kids) return;
    for (i = 0; i < c->nn; i++) if (c->n[i].parent == parent && c->n[i].v > 0) kids[m++] = i;
    for (i = 1; i < m; i++) { int t = kids[i]; for (j = i - 1; j >= 0 && c->n[kids[j]].v < c->n[t].v; j--) kids[j + 1] = kids[j]; kids[j + 1] = t; }
    squarify(c->n, kids, m, x, y, w, h);
    for (i = 0; i < m; i++) {
        TNode *k = &c->n[kids[i]];
        if (!k->leaf) {
            float head = 1.6f, pad = 0.3f;
            if (k->w > 2 * pad && k->h > head + pad) lay_children(c, kids[i], k->x + pad, k->y + head, k->w - 2 * pad, k->h - head - pad);
            else { int q; for (q = 0; q < c->nn; q++) if (c->n[q].parent == kids[i]) c->n[q].w = c->n[q].h = 0; }
        }
    }
    free(kids);
}

int dg_treemap(ExDiagram *d, DgLines *L) {
    TC c;
    const char *line;
    size_t ln;
    int i, stack_ind[64], stack_node[64], depth = 0;
    char *fmt;
    memset(&c, 0, sizeof c);
    c.d = d;
    read_format(&c, ",");
    if ((fmt = dg_config(d, "valueFormat")) != NULL) { read_format(&c, fmt); free(fmt); }
    while (!d->has_err && dg_next_line(L, &line, &ln)) {
        int ind = dg_indent(L, line);
        size_t p = 0, e;
        TNode nd;
        if (ln >= 8 && !strncmp(line, "classDef", 8)) { dg_classdef(&c.cls, line + 8, ln - 8); continue; }
        if (ln >= 8 && (!strncmp(line, "accTitle", 8) || !strncmp(line, "accDescr", 8))) continue;
        if (ln >= 5 && !strncmp(line, "title", 5) && (ln == 5 || line[5] == ' ')) { free(d->title); d->title = dg_clean_label(line + 5, ln - 5); continue; }
        memset(&nd, 0, sizeof nd);
        if (line[0] != '"') { dg_fail(d, "a name in quotes was expected: %.*s", (int)(ln > 30 ? 30 : ln), line); break; }
        e = 1;
        while (e < ln && line[e] != '"') e++;
        if (e >= ln) { dg_fail(d, "a name is not closed with \""); break; }
        nd.name = dg_strndup(line + 1, e - 1);
        p = e + 1;
        nd.leaf = 0;
        for (;;) {
            while (p < ln && line[p] == ' ') p++;
            if (ln - p >= 3 && !strncmp(line + p, ":::", 3)) {
                size_t c0 = p + 3;
                p = c0;
                while (p < ln && line[p] != ' ' && line[p] != ':' && line[p] != ';') p++;
                dg_add_classes(&nd.cls, line + c0, p - c0);
                continue;
            }
            if (p < ln && line[p] == ':' && !nd.leaf) {   /* `: value` */
                char tmp[48];
                size_t q = p + 1, st;
                const char *num;
                while (q < ln && line[q] == ' ') q++;
                st = q;
                while (q < ln && line[q] != ' ' && line[q] != ':') q++;
                if (q - st == 0 || q - st >= sizeof tmp) { dg_fail(d, "a value was expected after the colon"); break; }
                memcpy(tmp, line + st, q - st); tmp[q - st] = 0;
                num = dg_parse_number(tmp, &nd.v);
                if (!num || *num || nd.v < 0) { dg_fail(d, "the value is not a number of 0 or more: %s", tmp); break; }
                nd.leaf = 1;
                p = q;
                continue;
            }
            break;
        }
        if (!d->has_err && p < ln) dg_fail(d, "unexpected text: %.*s", (int)(ln - p > 20 ? 20 : ln - p), line + p);
        if (d->has_err) { free(nd.name); free(nd.cls); break; }
        while (depth > 0 && stack_ind[depth - 1] >= ind) depth--;
        nd.parent = depth > 0 ? stack_node[depth - 1] : -1;
        nd.depth = depth;
        if (nd.parent >= 0 && c.n[nd.parent].leaf) { dg_fail(d, "%s is under a leaf (a line with a value)", nd.name ? nd.name : ""); free(nd.name); free(nd.cls); break; }
        if (c.nn >= TM_MAX) { free(nd.name); free(nd.cls); dg_fail(d, "more than %d items", TM_MAX); break; }
        {
            TNode *t = realloc(c.n, (size_t)(c.nn + 1) * sizeof *t);
            if (!t) { free(nd.name); free(nd.cls); dg_fail(d, "out of memory"); break; }
            c.n = t;
        }
        c.n[c.nn] = nd;
        if (depth < 64) { stack_ind[depth] = ind; stack_node[depth] = c.nn; depth++; }
        c.nn++;
    }
    if (d->has_err) goto done;
    if (c.nn == 0) { dg_fail(d, "a treemap needs at least one item"); goto done; }
    for (i = c.nn - 1; i >= 0; i--) if (c.n[i].parent >= 0) c.n[c.n[i].parent].v += c.n[i].leaf ? c.n[i].v : (c.n[i].v);   /* sections add up their children (children come after their parent) */
    {
        int top = 0;
        for (i = 0; i < c.nn; i++) c.n[i].color = c.n[i].parent < 0 ? top++ : c.n[c.n[i].parent].color;
    }
    lay_children(&c, -1, 0, 0, 40.0f, 25.0f);
    for (i = 0; i < c.nn; i++) {   /* parents before children: sections under their children */
        const TNode *nd = &c.n[i];
        DgStyle sty = dg_style_of(&c.cls, nd->cls, NULL);
        size_t b0 = d->n, q;
        char val[128];
        if (nd->w < 0.05f || nd->h < 0.05f) continue;
        if (!nd->leaf) {
            dg_box(d, EXD_RECT, nd->x, nd->y, nd->w, nd->h, EXD_C_PANEL, EXD_C_CAT + nd->color % 13);
            if (nd->w > 3.0f) {
                char *fit = dg_wrap(d, nd->name, 0.85f, 1e9f);
                fmt_value(&c, nd->v, val, sizeof val);
                if (fit) {
                    char buf[400];
                    float tw;
                    snprintf(buf, sizeof buf, "%s  %s", fit, val);
                    dg_text_size(d, buf, strlen(buf), 0.85f, &tw, NULL);
                    if (tw > nd->w - 0.6f) snprintf(buf, sizeof buf, "%s", fit);
                    dg_text_size(d, buf, strlen(buf), 0.85f, &tw, NULL);
                    if (tw <= nd->w - 0.6f) dg_label(d, nd->x + 0.3f, nd->y + 0.8f, buf, strlen(buf), 1, 0.85f, EXD_C_TEXT, 1);
                    free(fit);
                }
            }
        } else {
            float tw, th;
            ExDItem *t;
            dg_box(d, EXD_RECT, nd->x, nd->y, nd->w, nd->h, EXD_C_CAT + nd->color % 13, EXD_C_LABEL_BG);
            if (d->n) d->items[d->n - 1].width = 0.06f;
            fmt_value(&c, nd->v, val, sizeof val);
            dg_text_size(d, nd->name, strlen(nd->name), 0.9f, &tw, &th);
            if (tw <= nd->w - 0.4f && th * 2.0f <= nd->h) {
                t = dg_label(d, nd->x + nd->w / 2.0f, nd->y + nd->h / 2.0f - th / 2.0f, nd->name, strlen(nd->name), 0, 0.9f, EXD_C_BEST, 1);
                if (t) t->fill = (uint8_t)(EXD_C_CAT + nd->color % 13);
                t = dg_label(d, nd->x + nd->w / 2.0f, nd->y + nd->h / 2.0f + th / 2.0f + 0.1f, val, strlen(val), 0, 0.8f, EXD_C_BEST, 0);
                if (t) t->fill = (uint8_t)(EXD_C_CAT + nd->color % 13);
            } else if (tw <= nd->w - 0.4f && th <= nd->h) {
                t = dg_label(d, nd->x + nd->w / 2.0f, nd->y + nd->h / 2.0f, nd->name, strlen(nd->name), 0, 0.9f, EXD_C_BEST, 1);
                if (t) t->fill = (uint8_t)(EXD_C_CAT + nd->color % 13);
            }
        }
        if (sty.has && b0 < d->n) {
            dg_style_box(d, &d->items[b0], NULL, &sty);
            for (q = b0 + 1; q < d->n; q++) if (d->items[q].kind == EXD_TEXT) dg_style_box(d, &d->items[b0], &d->items[q], &sty);
        }
    }
    dg_finalize(d, 0.8f);
done:
    for (i = 0; i < c.nn; i++) { free(c.n[i].name); free(c.n[i].cls); }
    free(c.n);
    dg_classes_free(&c.cls);
    return d->has_err ? -1 : 0;
}
