/* Mermaid radar charts (2026-12-07): `radar-beta` (or `radar`), `title`, `axis id["Label"], id2, ...` (on one or more lines), `curve id["Label"]{1, 2, 3}`
 * or `curve id{ axisId: 1, other: 2 }`, `max`, `min`, `ticks` (5), `graticule circle|polygon` and `showLegend true|false`. Axes run clockwise from the
 * top; the rings (circles or polygons) mark the ticks; a curve is a smooth closed line through its values (a cardinal spline of tension 0.17, as
 * Mermaid draws it) filled at 30 percent, in the category colors; a legend on the right. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "diagram_internal.h"

#define RD_MAX_AXES 64
#define RD_MAX_CURVES 32

typedef struct RAxis { char *id, *label; } RAxis;
typedef struct RCurve { char *id, *label; double v[RD_MAX_AXES]; int nv; } RCurve;

static int is_id_char(unsigned char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || c == '-' || c >= 0x80; }

static int kw(const char *s, size_t n, const char *w) { size_t l = strlen(w); return n >= l && !strncmp(s, w, l) && (n == l || s[l] == ' ' || s[l] == '\t'); }

/* `id` or `id["Label"]` at *p: the id and the label (both malloc'ed; the label may be NULL); 0 when there is no id */
static int name_at(ExDiagram *d, const char *s, size_t n, size_t *p, char **id, char **label) {
    size_t st;
    while (*p < n && (s[*p] == ' ' || s[*p] == '\t')) (*p)++;
    st = *p;
    while (*p < n && is_id_char((unsigned char)s[*p])) (*p)++;
    if (*p == st) return 0;
    *id = dg_strndup(s + st, *p - st);
    *label = NULL;
    if (*p + 1 < n && s[*p] == '[') {
        size_t e = *p + 1;
        while (e < n && s[e] != ']') e++;
        if (e >= n) { dg_fail(d, "a label is not closed with ]"); return -1; }
        *label = dg_clean_label(s + *p + 1, e - *p - 1);
        *p = e + 1;
    }
    return 1;
}

/* the closed cardinal spline through pts (n points), 8 steps a segment, into out (malloc'ed); returns the number of points */
static int cardinal_closed(const float *pt, int n, float tension, float **out) {
    int i, k, m = 0;
    float *o = malloc((size_t)n * 8 * 2 * sizeof *o), f = (1.0f - tension) / 2.0f;
    if (!o) return 0;
    for (i = 0; i < n; i++) {
        const float *p0 = &pt[2 * ((i + n - 1) % n)], *p1 = &pt[2 * i], *p2 = &pt[2 * ((i + 1) % n)], *p3 = &pt[2 * ((i + 2) % n)];
        float m1x = f * (p2[0] - p0[0]), m1y = f * (p2[1] - p0[1]), m2x = f * (p3[0] - p1[0]), m2y = f * (p3[1] - p1[1]);
        for (k = 0; k < 8; k++) {
            float t = (float)k / 8.0f, t2 = t * t, t3 = t2 * t;
            float h00 = 2 * t3 - 3 * t2 + 1, h10 = t3 - 2 * t2 + t, h01 = -2 * t3 + 3 * t2, h11 = t3 - t2;
            o[2 * m] = h00 * p1[0] + h10 * m1x + h01 * p2[0] + h11 * m2x;
            o[2 * m + 1] = h00 * p1[1] + h10 * m1y + h01 * p2[1] + h11 * m2y;
            m++;
        }
    }
    *out = o;
    return m;
}

int dg_radar(ExDiagram *d, DgLines *L) {
    RAxis ax[RD_MAX_AXES];
    RCurve *cv = NULL;
    int na = 0, nc = 0, i, k, ticks = 5, polygon = 0, legend = 1, has_max = 0, has_min = 0;
    double vmax = 0, vmin = 0;
    char *title = NULL;
    const char *line;
    size_t ln;
    memset(ax, 0, sizeof ax);
    cv = calloc(RD_MAX_CURVES, sizeof *cv);
    if (!cv) { dg_fail(d, "out of memory"); return -1; }
    while (!d->has_err && dg_next_line(L, &line, &ln)) {
        size_t p = 0;
        if (kw(line, ln, "title")) { free(title); title = dg_clean_label(line + 5, ln - 5); continue; }
        if (kw(line, ln, "accTitle") || kw(line, ln, "accDescr") || (ln >= 9 && (!strncmp(line, "accTitle:", 9) || !strncmp(line, "accDescr:", 9)))) continue;
        if (kw(line, ln, "axis")) {
            p = 4;
            for (;;) {
                char *id = NULL, *lab = NULL;
                int r = name_at(d, line, ln, &p, &id, &lab);
                if (r < 0) { free(id); break; }
                if (r == 0) { dg_fail(d, "an axis name was expected: %.*s", (int)(ln > 30 ? 30 : ln), line); break; }
                if (na >= RD_MAX_AXES) { free(id); free(lab); dg_fail(d, "more than %d axes", RD_MAX_AXES); break; }
                ax[na].id = id; ax[na].label = lab; na++;
                while (p < ln && line[p] == ' ') p++;
                if (p < ln && line[p] == ',') { p++; continue; }
                if (p < ln) dg_fail(d, "unexpected text after an axis: %.*s", (int)(ln - p > 20 ? 20 : ln - p), line + p);
                break;
            }
            continue;
        }
        if (kw(line, ln, "curve")) {
            char *id = NULL, *lab = NULL;
            RCurve *c;
            size_t e;
            p = 5;
            if (name_at(d, line, ln, &p, &id, &lab) <= 0) { free(id); if (!d->has_err) dg_fail(d, "a curve needs a name"); break; }
            if (nc >= RD_MAX_CURVES) { free(id); free(lab); dg_fail(d, "more than %d curves", RD_MAX_CURVES); break; }
            c = &cv[nc++];
            c->id = id; c->label = lab;
            while (p < ln && line[p] == ' ') p++;
            if (p >= ln || line[p] != '{') { dg_fail(d, "the values of a curve are in { }"); break; }
            e = p + 1;
            while (e < ln && line[e] != '}') e++;
            if (e >= ln) { dg_fail(d, "the values of a curve are not closed with }"); break; }
            for (k = 0; k < RD_MAX_AXES; k++) c->v[k] = NAN;
            p++;
            while (p < e && !d->has_err) {   /* `1, 2, 3` or `axis: 1, other: 2` */
                size_t q = p, st;
                double v;
                const char *num;
                char tmp[64];
                int which = c->nv;
                while (q < e && line[q] == ' ') q++;
                st = q;
                while (q < e && is_id_char((unsigned char)line[q]) && !(line[q] == '-' && q == st)) q++;
                {
                    size_t r = q;
                    while (r < e && line[r] == ' ') r++;
                    if (q > st && r < e && line[r] == ':') {   /* keyed */
                        which = -1;
                        for (k = 0; k < na; k++) if (strlen(ax[k].id) == q - st && !strncmp(ax[k].id, line + st, q - st)) which = k;
                        if (which < 0) { dg_fail(d, "no axis %.*s", (int)(q - st), line + st); break; }
                        q = r + 1;
                    } else q = st;
                }
                while (q < e && line[q] == ' ') q++;
                st = q;
                while (q < e && line[q] != ',') q++;
                if (q - st >= sizeof tmp) { dg_fail(d, "a value is too long"); break; }
                memcpy(tmp, line + st, q - st); tmp[q - st] = 0;
                num = dg_parse_number(tmp, &v);
                while (num && *num == ' ') num++;
                if (!num || *num) { dg_fail(d, "a curve value is not a number: %s", tmp); break; }
                if (which >= RD_MAX_AXES) { dg_fail(d, "more than %d values", RD_MAX_AXES); break; }
                c->v[which] = v;
                if (which >= c->nv) c->nv = which + 1;
                p = q < e ? q + 1 : q;
            }
            continue;
        }
        if (kw(line, ln, "max") || kw(line, ln, "min") || kw(line, ln, "ticks")) {
            int is_t = line[0] == 't';
            double v;
            char tmp[48];
            size_t kl = is_t ? 5 : 3;
            const char *num = NULL;
            if (ln - kl < sizeof tmp) { memcpy(tmp, line + kl, ln - kl); tmp[ln - kl] = 0; num = dg_parse_number(tmp, &v); }
            while (num && *num == ' ') num++;
            if (!num || *num) { dg_fail(d, "%.*s needs a number", (int)kl, line); break; }
            if (is_t) { if (v < 1 || v > 50) { dg_fail(d, "ticks is from 1 to 50"); break; } ticks = (int)v; }
            else if (line[1] == 'a') { vmax = v; has_max = 1; } else { vmin = v; has_min = 1; }
            continue;
        }
        if (kw(line, ln, "graticule")) {
            p = 9;
            while (p < ln && line[p] == ' ') p++;
            if (ln - p == 7 && !strncmp(line + p, "polygon", 7)) polygon = 1;
            else if (ln - p == 6 && !strncmp(line + p, "circle", 6)) polygon = 0;
            else { dg_fail(d, "graticule is circle or polygon"); break; }
            continue;
        }
        if (kw(line, ln, "showLegend")) { legend = !strstr(line, "false"); continue; }
        dg_fail(d, "unknown line: %.*s", (int)(ln > 30 ? 30 : ln), line);
    }
    if (d->has_err) goto done;
    if (na < 3) { dg_fail(d, "a radar chart needs at least three axes"); goto done; }
    for (i = 0; i < nc; i++) {
        for (k = 0; k < na; k++) if (isnan(cv[i].v[k])) { dg_fail(d, "the curve %s has no value for the axis %s", cv[i].id, ax[k].id); goto done; }
        if (cv[i].nv > na) { dg_fail(d, "the curve %s has more values than there are axes", cv[i].id); goto done; }
    }
    if (!has_max) { vmax = 0; for (i = 0; i < nc; i++) for (k = 0; k < na; k++) if (cv[i].v[k] > vmax) vmax = cv[i].v[k]; }
    if (!has_min) vmin = 0;
    if (vmax <= vmin) vmax = vmin + 1;
    {
        const float R = 10.0f;
        float lx = R + 4.5f, axis_f = 1.0f, label_f = -1.0f, tension = 0.17f;
        char *cfg;
        /* the config of Mermaid's radar (ISSUES 140): the length of the axis lines, where their names stand and how round the curves are */
        if ((cfg = dg_config(d, "axisScaleFactor")) != NULL) { double v = atof(cfg); if (v > 0.0 && v <= 3.0) axis_f = (float)v; free(cfg); }
        if ((cfg = dg_config(d, "axisLabelFactor")) != NULL) { double v = atof(cfg); if (v > 0.0 && v <= 3.0) label_f = (float)v; free(cfg); }
        if ((cfg = dg_config(d, "curveTension")) != NULL) { double v = atof(cfg); if (v >= 0.0 && v <= 1.0) tension = (float)v; free(cfg); }
        if (axis_f * R + 4.5f > lx) lx = axis_f * R + 4.5f;
        if (!title && d->title) title = dg_strndup(d->title, strlen(d->title));
        if (title) { free(d->title); d->title = title; title = NULL; }   /* drawn above by the shared title */
        for (k = 1; k <= ticks; k++) {   /* the rings */
            float r = R * (float)k / (float)ticks;
            if (!polygon) dg_box(d, EXD_ELLIPSE, -r, -r, 2 * r, 2 * r, EXD_C_NONE, EXD_C_MUTED);
            else {
                float pts[2 * (RD_MAX_AXES + 1)];
                for (i = 0; i <= na; i++) { double a = 6.283185307179586 * (double)(i % na) / na; pts[2 * i] = (float)sin(a) * r; pts[2 * i + 1] = -(float)cos(a) * r; }
                dg_line(d, pts, (size_t)na + 1, EXD_C_MUTED, 0, 0, 0);
            }
            if (d->n) d->items[d->n - 1].width = 0.04f;
        }
        for (k = 0; k < na; k++) {   /* the axes and their names */
            double a = 6.283185307179586 * (double)k / na;
            float ex = (float)sin(a), ey = -(float)cos(a), pts[4] = { 0, 0, 0, 0 };
            const char *lab = ax[k].label ? ax[k].label : ax[k].id;
            float lr = label_f > 0.0f ? R * label_f : R * axis_f + 0.8f;
            pts[2] = ex * R * axis_f; pts[3] = ey * R * axis_f;
            dg_line(d, pts, 2, EXD_C_MUTED, 0, 0, 0);
            dg_label(d, ex * lr, ey * lr, lab, strlen(lab), fabsf(ex) < 0.1f ? 0 : (ex > 0 ? 1 : 2), 0.9f, EXD_C_TEXT, 0);
        }
        for (i = 0; i < nc; i++) {   /* the curves: the area, then its line */
            float pts[2 * RD_MAX_AXES], *sm = NULL;
            int m;
            for (k = 0; k < na; k++) {
                double a = 6.283185307179586 * (double)k / na, r = (cv[i].v[k] - vmin) / (vmax - vmin);
                if (r < 0) r = 0;
                pts[2 * k] = (float)(sin(a) * r * R); pts[2 * k + 1] = -(float)(cos(a) * r * R);
            }
            m = cardinal_closed(pts, na, tension, &sm);
            if (m < 3) { free(sm); dg_fail(d, "out of memory"); goto done; }
            {
                ExDItem *ar = dg_add(d, EXD_AREA);
                if (ar) { ar->pt0 = dg_add_points(d, sm, (size_t)m); ar->npt = (uint32_t)m; ar->fill = (uint8_t)(EXD_C_CAT + i % 13); ar->x = 0; ar->y = 0; }
            }
            sm = realloc(sm, (size_t)(m + 1) * 2 * sizeof *sm);
            if (sm) { sm[2 * m] = sm[0]; sm[2 * m + 1] = sm[1]; dg_line(d, sm, (size_t)m + 1, EXD_C_CAT + i % 13, 0, 0, 0); }
            if (d->n) d->items[d->n - 1].width = 0.12f;
            free(sm);
        }
        if (legend && nc > 0) {
            float ly = -(float)nc * 1.7f / 2.0f;
            for (i = 0; i < nc; i++) {
                const char *lab = cv[i].label ? cv[i].label : cv[i].id;
                dg_box(d, EXD_RECT, lx, ly + (float)i * 1.7f - 0.55f, 1.1f, 1.1f, EXD_C_CAT + i % 13, EXD_C_CAT + i % 13);
                dg_label(d, lx + 1.7f, ly + (float)i * 1.7f, lab, strlen(lab), 1, 1.0f, EXD_C_TEXT, 0);
            }
        }
    }
    dg_finalize(d, 0.8f);
done:
    for (i = 0; i < na; i++) { free(ax[i].id); free(ax[i].label); }
    for (i = 0; i < nc; i++) { free(cv[i].id); free(cv[i].label); }
    free(cv); free(title);
    return d->has_err ? -1 : 0;
}
