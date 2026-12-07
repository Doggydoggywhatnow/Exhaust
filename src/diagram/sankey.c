/* Mermaid sankey diagrams (2026-12-07): `sankey` or `sankey-beta`, then CSV rows `source,target,value` (a field may be quoted, "" is a quote in it).
 * The layout follows d3-sankey, which Mermaid uses: a node's column is the longest path to it, nodes without outgoing flows go to the last column
 * (`nodeAlignment`: justify, the default, left, right or center), a node is as tall as the larger of its in- and outflow, the columns are spread over
 * the width and the nodes in a column are moved towards the flows that join them and pushed apart. A flow is a band as thick as its value from the
 * right side of its source to the left side of its target, in the source's color (`linkColor: target` for the target's, or a color). Labels stand
 * beside their node, on the right in the left half and on the left in the right half, with the value unless `showValues: false` (`prefix`,
 * `suffix`). A circular flow is an error, as in d3-sankey. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "diagram_internal.h"

#define SK_MAX_NODES 300
#define SK_MAX_LINKS 2000

typedef struct SNode { char *name; double in, out, value; int col, depth, height; float x, y, h, ys_out, ys_in; } SNode;
typedef struct SLink { int a, b; double v; float w, y0, y1; } SLink;

/* one CSV field from s at *p: quoted or plain, up to the next comma; malloc'ed, NULL when out of memory or a quote is not closed (*bad set) */
static char *csv_field(const char *s, size_t n, size_t *p, int *bad) {
    size_t i = *p, k = 0;
    char *o = malloc(n - i + 1);
    if (!o) { *bad = 2; return NULL; }
    while (i < n && s[i] == ' ') i++;
    if (i < n && s[i] == '"') {
        i++;
        for (;;) {
            if (i >= n) { *bad = 1; free(o); return NULL; }
            if (s[i] == '"') { if (i + 1 < n && s[i + 1] == '"') { o[k++] = '"'; i += 2; continue; } i++; break; }
            o[k++] = s[i++];
        }
        while (i < n && s[i] == ' ') i++;
    } else {
        while (i < n && s[i] != ',') o[k++] = s[i++];
        while (k && (o[k - 1] == ' ' || o[k - 1] == '\t')) k--;
    }
    o[k] = 0;
    *p = i;
    return o;
}

static int node_for(ExDiagram *d, SNode **nodes, int *nn, const char *name) {
    int i;
    SNode *t;
    for (i = 0; i < *nn; i++) if (!strcmp((*nodes)[i].name, name)) return i;
    if (*nn >= SK_MAX_NODES) { dg_fail(d, "more than %d nodes", SK_MAX_NODES); return -1; }
    t = realloc(*nodes, (size_t)(*nn + 1) * sizeof *t);
    if (!t) { dg_fail(d, "out of memory"); return -1; }
    *nodes = t;
    memset(&t[*nn], 0, sizeof t[0]);
    t[*nn].name = dg_strndup(name, strlen(name));
    if (!t[*nn].name) { dg_fail(d, "out of memory"); return -1; }
    return (*nn)++;
}

static void fmt_value(char *buf, size_t cap, double v, const char *pre, const char *suf) {   /* two decimals at most, as Mermaid rounds */
    char num[48];
    size_t l;
    snprintf(num, sizeof num, "%.2f", floor(v * 100.0 + 0.5) / 100.0);
    l = strlen(num);
    while (l > 0 && num[l - 1] == '0') num[--l] = 0;
    if (l > 0 && num[l - 1] == '.') num[--l] = 0;
    snprintf(buf, cap, "%s%s%s", pre ? pre : "", num, suf ? suf : "");
}

/* the column of each node: depth (longest path from a source) and height (longest path to a sink), by repeated passes; -1 on a cycle */
static int columns(SNode *nd, int nn, const SLink *lk, int nl) {
    int pass, i, changed = 1;
    for (pass = 0; changed; pass++) {
        if (pass > nn) return -1;
        changed = 0;
        for (i = 0; i < nl; i++) if (nd[lk[i].b].depth < nd[lk[i].a].depth + 1) { nd[lk[i].b].depth = nd[lk[i].a].depth + 1; changed = 1; }
    }
    for (changed = 1, pass = 0; changed; pass++) {
        if (pass > nn) return -1;
        changed = 0;
        for (i = 0; i < nl; i++) if (nd[lk[i].a].height < nd[lk[i].b].height + 1) { nd[lk[i].a].height = nd[lk[i].b].height + 1; changed = 1; }
    }
    return 0;
}

static int cmp_y_idx(const SNode *nd, int a, int b) { return nd[a].y < nd[b].y ? -1 : nd[a].y > nd[b].y; }

static void sort_column(const SNode *nd, int *ids, int m) {   /* insertion sort by y (columns are short) */
    int i, j;
    for (i = 1; i < m; i++) { int t = ids[i]; for (j = i - 1; j >= 0 && cmp_y_idx(nd, ids[j], t) > 0; j--) ids[j + 1] = ids[j]; ids[j + 1] = t; }
}

/* pushes the nodes of a column apart so they are `pad` apart and inside 0..H, moving them as little as d3-sankey does */
static void collisions(SNode *nd, int *ids, int m, float pad, float H) {
    int i;
    float y;
    sort_column(nd, ids, m);
    for (y = 0, i = 0; i < m; i++) { if (nd[ids[i]].y < y) nd[ids[i]].y = y; y = nd[ids[i]].y + nd[ids[i]].h + pad; }
    y -= pad;
    if (y > H) {   /* the bottom overflows: push back up, then down from the top once more */
        float yb = H;
        for (i = m - 1; i >= 0; i--) { if (nd[ids[i]].y + nd[ids[i]].h > yb) nd[ids[i]].y = yb - nd[ids[i]].h; yb = nd[ids[i]].y - pad; }
        for (y = 0, i = 0; i < m; i++) { if (nd[ids[i]].y < y) nd[ids[i]].y = y; y = nd[ids[i]].y + nd[ids[i]].h + pad; }
    }
}

int dg_sankey(ExDiagram *d, DgLines *L) {
    SNode *nd = NULL;
    SLink *lk = NULL;
    int nn = 0, nl = 0, capl = 0, i, j, ncol = 0, it, show = 1, align = 0, link_by = 0, link_role = 0, *ids = NULL, *colstart = NULL;
    char *pre = NULL, *suf = NULL, *cfg;
    const char *line;
    size_t ln;
    float W, H, nodew = 0.65f, pad = 0.65f, ky = 0;
    while (!d->has_err && dg_next_line(L, &line, &ln)) {
        size_t p = 0;
        int bad = 0, a, b;
        char *f[3] = { NULL, NULL, NULL };
        double v;
        const char *e;
        for (i = 0; i < 3; i++) {
            f[i] = csv_field(line, ln, &p, &bad);
            if (!f[i]) break;
            if (i < 2) { if (p >= ln || line[p] != ',') { bad = 3; break; } p++; }
        }
        if (!bad && p < ln) bad = 3;
        if (bad == 1) dg_fail(d, "a quoted field is not closed: %.*s", (int)(ln > 30 ? 30 : ln), line);
        else if (bad == 2) dg_fail(d, "out of memory");
        else if (bad == 3) dg_fail(d, "a row is `source,target,value`: %.*s", (int)(ln > 30 ? 30 : ln), line);
        else if (!(e = dg_parse_number(f[2], &v)) || *e || v < 0 || v != v) dg_fail(d, "the value is not a number: %.20s", f[2]);
        else if ((a = node_for(d, &nd, &nn, f[0])) >= 0 && (b = node_for(d, &nd, &nn, f[1])) >= 0) {
            if (a == b) dg_fail(d, "a flow from %s to itself", f[0]);
            else if (nl >= SK_MAX_LINKS) dg_fail(d, "more than %d flows", SK_MAX_LINKS);
            else {
                if (nl == capl) { int nc = capl ? capl * 2 : 16; SLink *t = realloc(lk, (size_t)nc * sizeof *t); if (!t) { dg_fail(d, "out of memory"); } else { lk = t; capl = nc; } }
                if (!d->has_err) { memset(&lk[nl], 0, sizeof lk[0]); lk[nl].a = a; lk[nl].b = b; lk[nl].v = v; nl++; }
            }
        }
        for (i = 0; i < 3; i++) free(f[i]);
    }
    if (d->has_err) goto done;
    if (nl == 0) { dg_fail(d, "a sankey diagram needs at least one row `source,target,value`"); goto done; }
    if ((cfg = dg_config(d, "showValues")) != NULL) { show = strcmp(cfg, "false") != 0; free(cfg); }
    if ((cfg = dg_config(d, "nodeAlignment")) != NULL) { align = !strcmp(cfg, "left") ? 1 : !strcmp(cfg, "right") ? 2 : !strcmp(cfg, "center") ? 3 : 0; free(cfg); }
    if ((cfg = dg_config(d, "linkColor")) != NULL) {
        uint32_t rgba;
        if (!strcmp(cfg, "target")) link_by = 1;
        else if (dg_parse_color(cfg, strlen(cfg), &rgba)) { link_by = 2; link_role = dg_color_role(d, rgba); }
        free(cfg);
    }
    pre = dg_config(d, "prefix"); suf = dg_config(d, "suffix");
    for (i = 0; i < nl; i++) { nd[lk[i].a].out += lk[i].v; nd[lk[i].b].in += lk[i].v; }
    for (i = 0; i < nn; i++) nd[i].value = nd[i].in > nd[i].out ? nd[i].in : nd[i].out;
    if (columns(nd, nn, lk, nl)) { dg_fail(d, "a flow goes round in a circle"); goto done; }
    for (i = 0; i < nn; i++) if (nd[i].depth + 1 > ncol) ncol = nd[i].depth + 1;
    for (i = 0; i < nn; i++) {
        int sink = nd[i].out <= 0, src = nd[i].in <= 0;
        switch (align) {
        case 1: nd[i].col = nd[i].depth; break;
        case 2: nd[i].col = ncol - 1 - nd[i].height; break;
        case 3:   /* d3's sankeyCenter: a source sits one column before the nearest of its targets */
            if (!src || sink) nd[i].col = nd[i].depth;
            else { int k, m = ncol; for (k = 0; k < nl; k++) if (lk[k].a == i && nd[lk[k].b].depth < m) m = nd[lk[k].b].depth; nd[i].col = m - 1; }
            break;
        default: nd[i].col = sink ? ncol - 1 : nd[i].depth; break;
        }
        if (nd[i].col < 0) nd[i].col = 0;
        if (nd[i].col >= ncol) nd[i].col = ncol - 1;
    }
    /* the nodes of each column, in the order they were named */
    ids = malloc((size_t)nn * sizeof *ids);
    colstart = calloc((size_t)ncol + 1, sizeof *colstart);
    if (!ids || !colstart) { dg_fail(d, "out of memory"); goto done; }
    for (i = 0; i < nn; i++) colstart[nd[i].col + 1]++;
    for (i = 0; i < ncol; i++) colstart[i + 1] += colstart[i];
    {
        int *fill = calloc((size_t)ncol, sizeof *fill), maxn = 0;
        if (!fill) { dg_fail(d, "out of memory"); goto done; }
        for (i = 0; i < nn; i++) ids[colstart[nd[i].col] + fill[nd[i].col]++] = i;
        free(fill);
        for (i = 0; i < ncol; i++) if (colstart[i + 1] - colstart[i] > maxn) maxn = colstart[i + 1] - colstart[i];
        if (show) pad += 0.95f;   /* room for the value under a name, as Mermaid adds 15 px */
        H = 25.0f;
        if ((float)maxn * (pad + 1.2f) > H) H = (float)maxn * (pad + 1.2f);   /* a crowded column gets the room its labels need */
        W = 37.5f;
        if ((float)ncol * 9.0f > W) W = (float)ncol * 9.0f;
        ky = 1e30f;
        for (i = 0; i < ncol; i++) {
            double sum = 0;
            int m = colstart[i + 1] - colstart[i];
            for (j = colstart[i]; j < colstart[i + 1]; j++) sum += nd[ids[j]].value;
            if (sum > 0) { float k = (H - (float)(m - 1) * pad) / (float)sum; if (k < ky) ky = k; }
        }
        if (ky > 1e29f) ky = 1.0f;
    }
    for (i = 0; i < nn; i++) {
        nd[i].h = (float)(nd[i].value * ky);
        nd[i].x = ncol > 1 ? (W - nodew) * (float)nd[i].col / (float)(ncol - 1) : 0.0f;
    }
    for (i = 0; i < nl; i++) lk[i].w = (float)(lk[i].v * ky);
    for (i = 0; i < ncol; i++) {   /* first places: stacked from the top */
        float y = 0;
        for (j = colstart[i]; j < colstart[i + 1]; j++) { nd[ids[j]].y = y; y += nd[ids[j]].h + pad; }
    }
    for (it = 0; it < 6; it++) {   /* d3-sankey's six relaxation passes, both ways */
        float alpha = powf(0.99f, (float)it);
        int dir;
        for (dir = 0; dir < 2; dir++) {
            int c0 = dir ? 1 : ncol - 2, c1 = dir ? ncol : -1, step = dir ? 1 : -1, c;
            for (c = c0; c != c1; c += step) {
                for (j = colstart[c]; j < colstart[c + 1]; j++) {
                    int n0 = ids[j], k;
                    double ys = 0, ws = 0;
                    for (k = 0; k < nl; k++) {
                        int other = dir ? (lk[k].b == n0 ? lk[k].a : -1) : (lk[k].a == n0 ? lk[k].b : -1);
                        double wv;
                        if (other < 0) continue;
                        wv = lk[k].v * (double)abs(nd[n0].col - nd[other].col);
                        ys += (double)(nd[other].y + nd[other].h / 2.0f) * wv; ws += wv;
                    }
                    if (ws > 0) nd[n0].y += ((float)(ys / ws) - nd[n0].h / 2.0f - nd[n0].y) * alpha;
                }
                collisions(nd, ids + colstart[c], colstart[c + 1] - colstart[c], pad, H);
            }
        }
    }
    {   /* the places of the flows at their ends: in the order of the other end, top to bottom */
        int *order = malloc((size_t)nl * sizeof *order), side;
        if (!order) { dg_fail(d, "out of memory"); goto done; }
        for (i = 0; i < nn; i++) { nd[i].ys_out = nd[i].y + (nd[i].h - (float)(nd[i].out * ky)) / 2.0f; nd[i].ys_in = nd[i].y + (nd[i].h - (float)(nd[i].in * ky)) / 2.0f; }
        for (side = 0; side < 2; side++) {
            for (i = 0; i < nl; i++) order[i] = i;
            for (i = 1; i < nl; i++) {   /* by the y of the far end */
                int t = order[i], k = i - 1;
                float ty = side ? nd[lk[t].a].y : nd[lk[t].b].y;
                while (k >= 0 && (side ? nd[lk[order[k]].a].y : nd[lk[order[k]].b].y) > ty) { order[k + 1] = order[k]; k--; }
                order[k + 1] = t;
            }
            for (i = 0; i < nl; i++) {
                SLink *l = &lk[order[i]];
                if (!side) { l->y0 = nd[l->a].ys_out + l->w / 2.0f; nd[l->a].ys_out += l->w; }
                else { l->y1 = nd[l->b].ys_in + l->w / 2.0f; nd[l->b].ys_in += l->w; }
            }
        }
        free(order);
    }
    for (i = 0; i < nl; i++) {   /* the bands: a horizontal-tangent cubic from source to target */
        float pts[2 * 17], x0 = nd[lk[i].a].x + nodew, x1 = nd[lk[i].b].x, xm = (x0 + x1) / 2.0f;
        int k;
        ExDItem *b;
        for (k = 0; k <= 16; k++) {
            float t = (float)k / 16.0f, u = 1.0f - t;
            pts[2 * k] = u * u * u * x0 + 3 * u * u * t * xm + 3 * u * t * t * xm + t * t * t * x1;
            pts[2 * k + 1] = (u * u * u + 3 * u * u * t) * lk[i].y0 + (3 * u * t * t + t * t * t) * lk[i].y1;
        }
        b = dg_add(d, EXD_BAND);
        if (!b) goto done;
        b->pt0 = dg_add_points(d, pts, 17); b->npt = 17; b->h = lk[i].w < 0.05f ? 0.05f : lk[i].w;
        b->fill = (uint8_t)(link_by == 2 ? link_role : EXD_C_CAT + (link_by == 1 ? lk[i].b : lk[i].a) % 13);
    }
    for (i = 0; i < nn; i++) {
        char buf[300], val[64];
        int right = nd[i].x + nodew / 2.0f < W / 2.0f;
        float cy = nd[i].y + nd[i].h / 2.0f;
        dg_box(d, EXD_RECT, nd[i].x, nd[i].y, nodew, nd[i].h < 0.05f ? 0.05f : nd[i].h, EXD_C_CAT + i % 13, EXD_C_CAT + i % 13);
        if (show) { fmt_value(val, sizeof val, nd[i].value, pre, suf); snprintf(buf, sizeof buf, "%s\n%s", nd[i].name, val); }
        else snprintf(buf, sizeof buf, "%s", nd[i].name);
        dg_label(d, right ? nd[i].x + nodew + 0.4f : nd[i].x - 0.4f, show ? cy - dg_line_height() * 0.9f / 2.0f : cy, buf, strlen(buf), right ? 1 : 2, 0.9f, EXD_C_TEXT, 0);
    }
    dg_finalize(d, 0.8f);
done:
    for (i = 0; i < nn; i++) free(nd[i].name);
    free(nd); free(lk); free(ids); free(colstart); free(pre); free(suf);
    return d->has_err ? -1 : 0;
}
