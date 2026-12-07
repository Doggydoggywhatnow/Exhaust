/* Mermaid quadrant charts (2026-12-07): `quadrantChart`, `title`, `x-axis Low --> High` (or one word), `y-axis Low --> High`, `quadrant-1` to `quadrant-4`
 * (top right, top left, bottom left, bottom right) and points `Name: [x, y]` with x and y from 0 to 1, optionally `radius: 12`, `color:` with a color,
 * `stroke-color`, `stroke-width` after the point and `:::class` with `classDef`. The square is 24 em; the quadrants take the theme's two fills in turn. */
#include <stdlib.h>
#include <string.h>

#include "diagram_internal.h"

typedef struct QPt { char *name; float x, y, r; DgStyle st; char *cls; } QPt;

static char *after_kw(const char *s, size_t n, size_t kl) { return dg_clean_label(s + kl, n - kl); }
static void axis(const char *s, size_t n, char **lo, char **hi) {   /* `Low --> High` or `Low` */
    size_t i;
    for (i = 0; i + 3 <= n; i++) if (!strncmp(s + i, "-->", 3)) { *lo = dg_clean_label(s, i); *hi = dg_clean_label(s + i + 3, n - i - 3); return; }
    *lo = dg_clean_label(s, n); *hi = NULL;
}

int dg_quadrant(ExDiagram *d, DgLines *L) {
    QPt *p = NULL;
    int np = 0, capp = 0, i;
    char *q[4] = {NULL, NULL, NULL, NULL}, *xl = NULL, *xh = NULL, *yl = NULL, *yh = NULL;
    DgClasses cls;
    const char *line;
    size_t ln;
    memset(&cls, 0, sizeof cls);
    while (!d->has_err && dg_next_line(L, &line, &ln)) {
        if (ln >= 5 && !strncmp(line, "title", 5) && (ln == 5 || line[5] == ' ')) { free(d->title); d->title = after_kw(line, ln, 5); continue; }
        if (ln >= 8 && (!strncmp(line, "accTitle", 8) || !strncmp(line, "accDescr", 8))) continue;
        if (ln >= 6 && !strncmp(line, "x-axis", 6)) { free(xl); free(xh); xl = xh = NULL; axis(line + 6, ln - 6, &xl, &xh); continue; }
        if (ln >= 6 && !strncmp(line, "y-axis", 6)) { free(yl); free(yh); yl = yh = NULL; axis(line + 6, ln - 6, &yl, &yh); continue; }
        if (ln >= 10 && !strncmp(line, "quadrant-", 9) && line[9] >= '1' && line[9] <= '4') { int k = line[9] - '1'; free(q[k]); q[k] = after_kw(line, ln, 10); continue; }
        if (ln >= 8 && !strncmp(line, "classDef", 8)) { dg_classdef(&cls, line + 8, ln - 8); continue; }
        {
            size_t b = 0, e, ne;
            float v[2];
            int k;
            while (b < ln && line[b] != '[') b++;
            e = b;
            while (e < ln && line[e] != ']') e++;
            if (b >= ln || e >= ln) { dg_fail(d, "a point is `Name: [x, y]`: %.*s", (int)(ln > 30 ? 30 : ln), line); break; }
            {
                const char *c = line + b + 1;
                char buf[64];
                size_t m = e - b - 1;
                const char *r;
                double dv;
                if (m >= sizeof buf) { dg_fail(d, "a point's place is two numbers from 0 to 1"); break; }
                memcpy(buf, c, m); buf[m] = 0;
                r = dg_parse_number(buf, &dv);
                if (!r) { dg_fail(d, "a point's place is two numbers from 0 to 1"); break; }
                v[0] = (float)dv;
                while (*r == ' ' || *r == ',') r++;
                if (!dg_parse_number(r, &dv)) { dg_fail(d, "a point's place is two numbers from 0 to 1"); break; }
                v[1] = (float)dv;
            }
            for (k = 0; k < 2; k++) if (v[k] < 0 || v[k] > 1) { dg_fail(d, "a point's place is two numbers from 0 to 1: %.*s", (int)(ln > 30 ? 30 : ln), line); break; }
            if (d->has_err) break;
            if (np >= 500) { dg_fail(d, "more than 500 points"); break; }
            if (np == capp) { int nc = capp ? capp * 2 : 16; QPt *t = realloc(p, (size_t)nc * sizeof *t); if (!t) { dg_fail(d, "out of memory"); break; } p = t; capp = nc; }
            memset(&p[np], 0, sizeof p[np]);
            ne = b;
            while (ne > 0 && (line[ne - 1] == ' ' || line[ne - 1] == ':')) ne--;
            {
                size_t k2;
                for (k2 = 0; k2 + 2 < ne; k2++) if (!strncmp(line + k2, ":::", 3)) { p[np].cls = dg_strndup(line + k2 + 3, ne - k2 - 3); ne = k2; break; }
            }
            p[np].name = dg_clean_label(line, ne);
            p[np].x = v[0]; p[np].y = v[1]; p[np].r = 0.45f;
            {   /* `radius: 12, color: (a color), stroke-color: (a color), stroke-width: 2px` */
                size_t a = e + 1;
                while (a < ln) {
                    size_t z = a;
                    while (z < ln && line[z] != ',') z++;
                    {
                        size_t s0 = a;
                        while (s0 < z && line[s0] == ' ') s0++;
                        if (z - s0 > 7 && !strncmp(line + s0, "radius:", 7)) { double rv; char rb[32]; size_t m = z - s0 - 7 < 31 ? z - s0 - 7 : 31; memcpy(rb, line + s0 + 7, m); rb[m] = 0; if (dg_parse_number(rb, &rv) && rv > 0 && rv < 200) p[np].r = (float)rv / 16.0f; }
                        else if (z - s0 > 13 && !strncmp(line + s0, "stroke-color:", 13)) { char sb[80]; size_t m = z - s0 < 70 ? z - s0 : 70; memcpy(sb, "stroke:", 7); memcpy(sb + 7, line + s0 + 13, m - 13); dg_style_parse(sb, 7 + m - 13, &p[np].st); }
                        else if (z - s0 > 6 && !strncmp(line + s0, "color:", 6)) { char sb[80]; size_t m = z - s0 < 70 ? z - s0 : 70; memcpy(sb, "fill:", 5); memcpy(sb + 5, line + s0 + 6, m - 6); dg_style_parse(sb, 5 + m - 6, &p[np].st); }
                        else dg_style_parse(line + s0, z - s0, &p[np].st);
                    }
                    a = z + 1;
                }
            }
            np++;
        }
    }
    if (d->has_err) goto done;
    {
        const float S = 24.0f, H = S / 2.0f, left = yl || yh ? 2.4f : 0.6f;
        const int qx[4] = {1, 0, 0, 1}, qy[4] = {0, 0, 1, 1};
        float top = 0.0f;
        for (i = 0; i < 4; i++) {   /* the quadrants and their names near their top */
            float x0 = left + (float)qx[i] * H, y0 = top + (float)qy[i] * H;
            size_t ti;
            dg_box(d, EXD_RECT, x0, y0, H, H, i % 2 == 0 ? EXD_C_NODE_FILL : EXD_C_PANEL, EXD_C_NONE);   /* a checkerboard of the theme's fills */
            if (q[i]) {
                ti = d->n;
                dg_label(d, x0 + H / 2.0f, y0 + (np ? 1.2f : H / 2.0f), q[i], strlen(q[i]), 0, 1.0f, EXD_C_TEXT, 1);
                (void)ti;
            }
        }
        {
            float l1[4], l2[4];
            l1[0] = left + H; l1[1] = top; l1[2] = left + H; l1[3] = top + S;
            l2[0] = left; l2[1] = top + H; l2[2] = left + S; l2[3] = top + H;
            dg_line(d, l1, 2, EXD_C_NODE_STROKE, 0, 0, 0);
            dg_line(d, l2, 2, EXD_C_NODE_STROKE, 0, 0, 0);
            dg_box(d, EXD_RECT, left, top, S, S, EXD_C_NONE, EXD_C_NODE_STROKE);
        }
        if (xl) dg_label(d, left + (xh ? H / 2.0f : H), top + S + 1.0f, xl, strlen(xl), 0, 0.95f, EXD_C_TEXT, 0);
        if (xh) dg_label(d, left + H + H / 2.0f, top + S + 1.0f, xh, strlen(xh), 0, 0.95f, EXD_C_TEXT, 0);
        if (yl) dg_label(d, left - 0.6f, top + (yh ? H + H / 2.0f : H), yl, strlen(yl), 2, 0.95f, EXD_C_TEXT, 0);
        if (yh) dg_label(d, left - 0.6f, top + H / 2.0f, yh, strlen(yh), 2, 0.95f, EXD_C_TEXT, 0);
        for (i = 0; i < np; i++) {
            float cx = left + p[i].x * S, cy = top + (1.0f - p[i].y) * S, r = p[i].r;
            DgStyle st = dg_style_of(&cls, p[i].cls, &p[i].st);
            size_t bi = d->n;
            dg_box(d, EXD_ELLIPSE, cx - r, cy - r, 2 * r, 2 * r, EXD_C_ACCENT, EXD_C_NODE_STROKE);
            if (bi < d->n) dg_style_box(d, &d->items[bi], NULL, &st);
            dg_label(d, cx, cy + r + 0.75f, p[i].name, strlen(p[i].name), 0, 0.85f, EXD_C_TEXT, 0);
        }
    }
    dg_finalize(d, 0.8f);
done:
    for (i = 0; i < np; i++) { free(p[i].name); free(p[i].cls); }
    for (i = 0; i < 4; i++) free(q[i]);
    free(p); free(xl); free(xh); free(yl); free(yh);
    dg_classes_free(&cls);
    return d->has_err ? -1 : 0;
}
