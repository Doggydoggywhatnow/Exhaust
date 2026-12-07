/* Mermaid XY charts (2026-12-07): `xychart` or `xychart-beta`, optionally `horizontal`; `title "..."`; `x-axis [a, b, "c d"]` (categories) or
 * `x-axis "title" 0 --> 100` (numbers), either with an optional title first; `y-axis "title" 0 --> 100` (the range is taken from the data when not
 * given); `bar [1, 2, 3]` and `line [1, 2, 3]`, as many as wanted, each value optionally followed by a quoted label (`[25 "Launch", 45]`). The plot is
 * 30 by 18 em with ticks at round numbers; bars of several series stand side by side, lines join their points; series take the category colors. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "diagram_internal.h"

typedef struct XSeries { int bar; double *v; char **lab; int n; } XSeries;

enum { XY_MAX = 500 };

static size_t skip_sp(const char *s, size_t n, size_t p) { while (p < n && (s[p] == ' ' || s[p] == '\t')) p++; return p; }
/* reads an optional quoted or bare title at p (up to `[` or a number); returns the new position */
static size_t read_title(const char *s, size_t n, size_t p, char **title) {
    p = skip_sp(s, n, p);
    if (p < n && s[p] == '"') {
        size_t e = p + 1;
        while (e < n && s[e] != '"') e++;
        free(*title); *title = dg_clean_label(s + p + 1, e - p - 1);
        return e < n ? e + 1 : e;
    }
    if (p < n && s[p] != '[' && s[p] != '-' && s[p] != '+' && !(s[p] >= '0' && s[p] <= '9')) {
        size_t e = p;
        while (e < n && s[e] != ' ' && s[e] != '[') e++;
        free(*title); *title = dg_clean_label(s + p, e - p);
        return e;
    }
    return p;
}
static int read_range(const char *s, size_t n, size_t p, double *lo, double *hi) {   /* `0 --> 100` */
    char buf[96];
    const char *r;
    size_t m = n - p < sizeof buf - 1 ? n - p : sizeof buf - 1;
    memcpy(buf, s + p, m); buf[m] = 0;
    r = dg_parse_number(buf, lo);
    if (!r) return 0;
    while (*r == ' ') r++;
    if (strncmp(r, "-->", 3)) return 0;
    return dg_parse_number(r + 3, hi) != NULL;
}
/* `[a, "b c", d]` into items (malloc'ed strings); returns the count or -1 */
static int read_list(const char *s, size_t n, size_t p, char ***out) {
    char **v = NULL;
    int cnt = 0;
    p = skip_sp(s, n, p);
    if (p >= n || s[p] != '[') return -1;
    p++;
    while (p < n && s[p] != ']') {
        size_t a, e;
        char **t;
        p = skip_sp(s, n, p);
        if (p < n && s[p] == '"') { a = p + 1; e = a; while (e < n && s[e] != '"') e++; p = e < n ? e + 1 : e; }
        else { a = p; while (p < n && s[p] != ',' && s[p] != ']') p++; e = p; while (e > a && s[e - 1] == ' ') e--; }
        if (cnt >= XY_MAX || !(t = realloc(v, (size_t)(cnt + 1) * sizeof *t))) { int i; for (i = 0; i < cnt; i++) free(v[i]); free(v); return -1; }
        v = t; v[cnt++] = dg_clean_label(s + a, e - a);
        p = skip_sp(s, n, p);
        if (p < n && s[p] == ',') p++;
    }
    if (p >= n) { int i; for (i = 0; i < cnt; i++) free(v[i]); free(v); return -1; }
    *out = v;
    return cnt;
}
static double nice_step(double range, int want) {
    double raw = range / (want > 0 ? want : 1), mag = pow(10.0, floor(log10(raw > 0 ? raw : 1))), f = raw / mag;
    return (f <= 1 ? 1 : f <= 2 ? 2 : f <= 5 ? 5 : 10) * mag;
}
static void fmt_num(double v, char *buf, size_t cap) {
    if (fabs(v - floor(v + 0.5)) < 1e-9) snprintf(buf, cap, "%.0f", v);
    else snprintf(buf, cap, "%.6g", v);
}

int dg_xychart(ExDiagram *d, DgLines *L, const char *first, size_t flen) {
    XSeries s[16];
    char **cats = NULL, *xt = NULL, *yt = NULL;
    int ns = 0, ncat = -1, horizontal = 0, i, k, xnum = 0, yrange = 0;
    double xlo = 0, xhi = 0, ylo = 0, yhi = 0;
    const char *line;
    size_t ln;
    memset(s, 0, sizeof s);
    { size_t p = 0; while (p < flen && first[p] != ' ') p++; p = skip_sp(first, flen, p); if (flen - p >= 10 && !strncmp(first + p, "horizontal", 10)) horizontal = 1; }
    while (!d->has_err && dg_next_line(L, &line, &ln)) {
        if (ln >= 5 && !strncmp(line, "title", 5) && (ln == 5 || line[5] == ' ')) { char *t = NULL; read_title(line, ln, 5, &t); if (t) { free(d->title); d->title = t; } continue; }
        if (ln >= 8 && (!strncmp(line, "accTitle", 8) || !strncmp(line, "accDescr", 8))) continue;
        if (ln >= 6 && !strncmp(line, "x-axis", 6)) {
            size_t p = read_title(line, ln, 6, &xt);
            p = skip_sp(line, ln, p);
            if (p < ln && line[p] == '[') { if (cats) { for (k = 0; k < ncat; k++) free(cats[k]); free(cats); cats = NULL; } ncat = read_list(line, ln, p, &cats); if (ncat < 0) { dg_fail(d, "x-axis: a list of categories in [ ] was expected"); break; } xnum = 0; }
            else if (p < ln) { if (!read_range(line, ln, p, &xlo, &xhi)) { dg_fail(d, "x-axis: a range `min --> max` was expected"); break; } xnum = 1; }
            continue;
        }
        if (ln >= 6 && !strncmp(line, "y-axis", 6)) {
            size_t p = read_title(line, ln, 6, &yt);
            p = skip_sp(line, ln, p);
            if (p < ln) { if (!read_range(line, ln, p, &ylo, &yhi)) { dg_fail(d, "y-axis: a range `min --> max` was expected"); break; } yrange = 1; }
            continue;
        }
        if ((ln >= 3 && !strncmp(line, "bar", 3)) || (ln >= 4 && !strncmp(line, "line", 4))) {
            int bar = line[0] == 'b';
            char **items = NULL;
            int cnt;
            size_t p = bar ? 3 : 4;
            { char *ignored = NULL; size_t q = skip_sp(line, ln, p); if (q < ln && line[q] != '[') p = read_title(line, ln, p, &ignored); free(ignored); }   /* a series' name */
            cnt = read_list(line, ln, p, &items);
            if (cnt < 0) { dg_fail(d, "a series is a list of numbers in [ ]: %.*s", (int)(ln > 30 ? 30 : ln), line); break; }
            if (ns >= 16) { for (k = 0; k < cnt; k++) free(items[k]); free(items); dg_fail(d, "more than 16 series"); break; }
            s[ns].bar = bar; s[ns].n = cnt;
            s[ns].v = calloc((size_t)(cnt ? cnt : 1), sizeof(double)); s[ns].lab = calloc((size_t)(cnt ? cnt : 1), sizeof(char *));
            if (!s[ns].v || !s[ns].lab) { for (k = 0; k < cnt; k++) free(items[k]); free(items); free(s[ns].v); free(s[ns].lab); dg_fail(d, "out of memory"); break; }
            for (k = 0; k < cnt && !d->has_err; k++) {   /* `25` or `25 Launch` (the quotes were taken off) */
                const char *r = dg_parse_number(items[k], &s[ns].v[k]);
                if (!r) dg_fail(d, "a series value is not a number: %s", items[k]);
                else { while (*r == ' ') r++; if (*r) s[ns].lab[k] = dg_clean_label(r, strlen(r)); }   /* without its quotes */
            }
            for (k = 0; k < cnt; k++) free(items[k]);
            free(items);
            ns++;
            continue;
        }
        dg_fail(d, "unknown line: %.*s", (int)(ln > 30 ? 30 : ln), line);
    }
    if (!d->has_err && ns == 0) dg_fail(d, "the chart has no bar or line");
    if (d->has_err) goto done;
    {
        const float W = 30.0f, H = 18.0f;
        int npts = 0;
        double dmin = 0, dmax = 0, step, t;
        float left = 0, ylab_w = 0, base;
        size_t start = d->n;
        for (i = 0; i < ns; i++) if (s[i].n > npts) npts = s[i].n;
        if (ncat > npts) npts = ncat;
        for (i = 0; i < ns; i++) for (k = 0; k < s[i].n; k++) { if ((i == 0 && k == 0) || s[i].v[k] < dmin) dmin = s[i].v[k]; if ((i == 0 && k == 0) || s[i].v[k] > dmax) dmax = s[i].v[k]; }
        if (!yrange) { ylo = dmin < 0 ? dmin : 0; yhi = dmax; if (yhi <= ylo) yhi = ylo + 1; }
        if (yhi <= ylo) { dg_fail(d, "y-axis: the end of the range must be above its start"); goto done; }
        step = nice_step(yhi - ylo, 5);
        for (t = ceil(ylo / step) * step; t <= yhi + step * 1e-6; t += step) {   /* the value axis: grid lines and numbers */
            char buf[40];
            float tw, th;
            fmt_num(fabs(t) < step * 1e-9 ? 0 : t, buf, sizeof buf);
            dg_text_size(d, buf, strlen(buf), 0.8f, &tw, &th);
            if (tw > ylab_w) ylab_w = tw;
        }
        left = ylab_w + 1.0f + (yt ? 2.0f : 0.0f);
        for (t = ceil(ylo / step) * step; t <= yhi + step * 1e-6; t += step) {
            char buf[40];
            float y = H - (float)((t - ylo) / (yhi - ylo)) * H, q[4];
            fmt_num(fabs(t) < step * 1e-9 ? 0 : t, buf, sizeof buf);
            q[0] = left; q[1] = y; q[2] = left + W; q[3] = y;
            dg_line(d, q, 2, EXD_C_PANEL, 0, 0, 0);
            dg_label(d, left - 0.5f, y, buf, strlen(buf), horizontal ? 0 : 2, 0.8f, EXD_C_MUTED, 0);
        }
        {
            float ax[6];
            ax[0] = left; ax[1] = 0; ax[2] = left; ax[3] = H; ax[4] = left + W; ax[5] = H;
            dg_line(d, ax, 3, EXD_C_NODE_STROKE, 0, 0, 0);
        }
        base = H - (float)((ylo > 0 ? ylo : yhi < 0 ? yhi : 0) - ylo) / (float)(yhi - ylo) * H;
        {
            int nbar = 0, bi = 0;
            float slot = npts ? W / (float)npts : W;
            for (i = 0; i < ns; i++) if (s[i].bar) nbar++;
            for (k = 0; k < npts; k++) {   /* the category names, or numbers for a numeric x axis */
                char buf[40];
                const char *lab = NULL;
                if (!xnum && cats && k < ncat) lab = cats[k];
                else if (xnum) { fmt_num(npts > 1 ? xlo + (xhi - xlo) * k / (npts - 1) : xlo, buf, sizeof buf); lab = buf; }
                if (lab) dg_label(d, left + slot * ((float)k + 0.5f), horizontal ? H + 0.5f : H + 0.9f, lab, strlen(lab), horizontal ? 1 : 0, 0.8f, EXD_C_TEXT, 0);
            }
            for (i = 0; i < ns; i++) {
                int color = EXD_C_CAT + i % 13;
                if (s[i].bar) {
                    float bw = slot * 0.8f / (float)(nbar ? nbar : 1);
                    for (k = 0; k < s[i].n; k++) {
                        float v = (float)((s[i].v[k] - ylo) / (yhi - ylo)), top = H - v * H, x = left + slot * (float)k + slot * 0.1f + bw * (float)bi;
                        if (top < 0) top = 0;
                        if (top > H) top = H;
                        dg_box(d, EXD_RECT, x, top < base ? top : base, bw, fabsf(base - top), color, color);
                        if (s[i].lab[k]) dg_label(d, x + bw / 2.0f, (top < base ? top : base) - 0.7f, s[i].lab[k], strlen(s[i].lab[k]), 0, 0.75f, EXD_C_TEXT, 0);
                    }
                    bi++;
                } else {
                    float *q = malloc((size_t)(s[i].n ? s[i].n : 1) * 2 * sizeof(float));
                    if (!q) continue;
                    for (k = 0; k < s[i].n; k++) { q[2 * k] = left + slot * ((float)k + 0.5f); q[2 * k + 1] = H - (float)((s[i].v[k] - ylo) / (yhi - ylo)) * H; }
                    if (s[i].n >= 2) { ExDItem *it = dg_line(d, q, (size_t)s[i].n, color, 0, 0, 0); if (it) it->width = 0.18f; }
                    for (k = 0; k < s[i].n; k++) {
                        dg_box(d, EXD_ELLIPSE, q[2 * k] - 0.3f, q[2 * k + 1] - 0.3f, 0.6f, 0.6f, color, color);
                        if (s[i].lab[k]) dg_label(d, q[2 * k], q[2 * k + 1] - 1.0f, s[i].lab[k], strlen(s[i].lab[k]), 0, 0.75f, EXD_C_TEXT, 0);
                    }
                    free(q);
                }
            }
        }
        if (horizontal) {   /* turned on its side: the categories down the left, the values along the bottom, growing to the right */
            dg_transpose(d, start, 0);
            dg_mirror_x(d, start);
            if (yt) dg_label(d, -H / 2.0f, left + W + 2.0f, yt, strlen(yt), 0, 0.9f, EXD_C_TEXT, 1);
            if (xt) dg_label(d, -H - 0.5f, left - 1.4f, xt, strlen(xt), 2, 0.9f, EXD_C_TEXT, 1);
        } else {
            if (xt) dg_label(d, left + W / 2.0f, H + 2.4f, xt, strlen(xt), 0, 0.9f, EXD_C_TEXT, 1);
            if (yt) dg_label(d, 0.0f, -1.4f, yt, strlen(yt), 1, 0.9f, EXD_C_TEXT, 1);
        }
    }
    dg_finalize(d, 0.8f);
done:
    for (i = 0; i < ns; i++) { for (k = 0; k < s[i].n; k++) free(s[i].lab[k]); free(s[i].lab); free(s[i].v); }
    if (cats) { for (k = 0; k < ncat; k++) free(cats[k]); free(cats); }
    free(xt); free(yt);
    return d->has_err ? -1 : 0;
}
