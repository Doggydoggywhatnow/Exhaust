/* Mermaid timelines (2026-12-07): `timeline`, `title`, `section Name`, then `period : event : event` lines; a line that starts with `:` adds events to
 * the period above. Periods are boxes in a row (in their section's color, or each in its own when there are no sections), with their events in boxes
 * below and a dashed line down from the period; a section's name is a band above its periods. `accTitle` and `accDescr` are read and ignored. */
#include <stdlib.h>
#include <string.h>

#include "diagram_internal.h"

typedef struct TEv { char *text; float w, h; } TEv;
typedef struct TPer { char *text; int sec; TEv *ev; int nev, capev; float w, h, x; } TPer;

static int add_event(ExDiagram *d, TPer *p, const char *s, size_t n) {
    while (n && *s == ' ') { s++; n--; }
    while (n && s[n - 1] == ' ') n--;
    if (!n) return 0;
    if (p->nev >= 200) { dg_fail(d, "more than 200 events in a period"); return -1; }
    if (p->nev == p->capev) { int nc = p->capev ? p->capev * 2 : 4; TEv *t = realloc(p->ev, (size_t)nc * sizeof *t); if (!t) { dg_fail(d, "out of memory"); return -1; } p->ev = t; p->capev = nc; }
    p->ev[p->nev].text = dg_clean_label(s, n);
    if (!p->ev[p->nev].text) { dg_fail(d, "out of memory"); return -1; }
    p->nev++;
    return 0;
}
static int add_events(ExDiagram *d, TPer *p, const char *s, size_t n) {   /* `: a : b` */
    size_t a = 0;
    while (a < n) {
        size_t b = a;
        while (b < n && s[b] != ':') b++;
        if (add_event(d, p, s + a, b - a)) return -1;
        a = b + 1;
    }
    return 0;
}

int dg_timeline(ExDiagram *d, DgLines *L) {
    TPer *p = NULL;
    char **sec = NULL;
    int np = 0, capp = 0, ns = 0, i, k;
    const char *line;
    size_t ln;
    while (!d->has_err && dg_next_line(L, &line, &ln)) {
        if (ln >= 5 && !strncmp(line, "title", 5) && (ln == 5 || line[5] == ' ')) { free(d->title); d->title = dg_clean_label(line + 5, ln - 5); continue; }
        if (ln >= 8 && (!strncmp(line, "accTitle", 8) || !strncmp(line, "accDescr", 8))) continue;
        if (ln >= 7 && !strncmp(line, "section", 7) && (ln == 7 || line[7] == ' ')) {
            char **t;
            if (ns >= 100) { dg_fail(d, "more than 100 sections"); break; }
            t = realloc(sec, (size_t)(ns + 1) * sizeof *t);
            if (!t) { dg_fail(d, "out of memory"); break; }
            sec = t; sec[ns++] = dg_clean_label(line + 7, ln - 7);
            continue;
        }
        if (line[0] == ':') {
            if (np == 0) { dg_fail(d, "an event needs a time period above it"); break; }
            add_events(d, &p[np - 1], line + 1, ln - 1);
            continue;
        }
        {
            size_t c = 0;
            while (c < ln && line[c] != ':') c++;
            if (np >= 200) { dg_fail(d, "more than 200 time periods"); break; }
            if (np == capp) { int nc = capp ? capp * 2 : 8; TPer *t = realloc(p, (size_t)nc * sizeof *t); if (!t) { dg_fail(d, "out of memory"); break; } p = t; capp = nc; }
            memset(&p[np], 0, sizeof p[np]);
            {
                size_t e = c;
                while (e > 0 && line[e - 1] == ' ') e--;
                p[np].text = dg_clean_label(line, e);
            }
            p[np].sec = ns - 1;
            np++;
            if (c < ln) add_events(d, &p[np - 1], line + c + 1, ln - c - 1);
        }
    }
    if (!d->has_err && np == 0 && !d->title) dg_fail(d, "the timeline is empty");
    if (d->has_err) goto done;
    {
        const float gap = 0.8f, col_min = 8.0f;
        float x = 0, per_h = 0, ev_top, sec_h = 0.0f;
        for (k = 0; k < ns; k++) { float tw, th; dg_text_size(d, sec[k], strlen(sec[k]), 1.0f, &tw, &th); if (th + 1.4f > sec_h) sec_h = th + 1.4f; }
        for (i = 0; i < np; i++) {   /* sizes: a column is as wide as its widest box */
            float tw, th, w;
            dg_text_size(d, p[i].text, strlen(p[i].text), 1.0f, &tw, &th);
            w = tw + 1.6f; p[i].h = th + 1.0f;
            for (k = 0; k < p[i].nev; k++) {
                float ew, eh;
                dg_text_size(d, p[i].ev[k].text, strlen(p[i].ev[k].text), 0.92f, &ew, &eh);
                p[i].ev[k].w = ew + 1.4f; p[i].ev[k].h = eh + 0.8f;
                if (p[i].ev[k].w > w) w = p[i].ev[k].w;
            }
            p[i].w = w < col_min ? col_min : w;
            if (p[i].h > per_h) per_h = p[i].h;
            p[i].x = x; x += p[i].w + gap;
        }
        ev_top = sec_h + per_h + 1.4f;
        for (k = 0; k < ns; k++) {   /* section bands over their periods */
            float x0 = 1e9f, x1 = -1e9f;
            int any = 0;
            size_t ti;
            for (i = 0; i < np; i++) if (p[i].sec == k) { if (p[i].x < x0) x0 = p[i].x; if (p[i].x + p[i].w > x1) x1 = p[i].x + p[i].w; any = 1; }
            if (!any) continue;
            dg_box(d, EXD_ROUND, x0, 0, x1 - x0, sec_h - 0.4f, EXD_C_CAT + k % 13, EXD_C_CAT + k % 13);
            ti = d->n;
            dg_label(d, (x0 + x1) / 2.0f, dg_first_line_y((sec_h - 0.4f) / 2.0f, sec[k], 1.0f), sec[k], strlen(sec[k]), 0, 1.0f, EXD_C_BEST, 1);
            if (ti < d->n) d->items[ti].fill = (uint8_t)(EXD_C_CAT + k % 13);
        }
        for (i = 0; i < np; i++) {
            int color = ns ? EXD_C_CAT + (p[i].sec >= 0 ? p[i].sec : 0) % 13 : EXD_C_CAT + i % 13;
            float cx = p[i].x + p[i].w / 2.0f, y = ev_top, bottom = ev_top, q[4];
            size_t ti;
            for (k = 0; k < p[i].nev; k++) bottom += p[i].ev[k].h + 0.6f;
            q[0] = cx; q[1] = sec_h + per_h; q[2] = cx; q[3] = bottom > ev_top ? bottom - 0.6f : ev_top;
            if (p[i].nev) dg_line(d, q, 2, EXD_C_LINE, 1, 0, 0);
            dg_box(d, EXD_ROUND, p[i].x, sec_h, p[i].w, per_h, color, color);
            ti = d->n;
            dg_label(d, cx, dg_first_line_y(sec_h + per_h / 2.0f, p[i].text, 1.0f), p[i].text, strlen(p[i].text), 0, 1.0f, EXD_C_BEST, 1);
            if (ti < d->n) d->items[ti].fill = (uint8_t)color;
            for (k = 0; k < p[i].nev; k++) {
                const TEv *e = &p[i].ev[k];
                dg_box(d, EXD_ROUND, p[i].x, y, p[i].w, e->h, EXD_C_NODE_FILL, color);
                dg_label(d, cx, dg_first_line_y(y + e->h / 2.0f, e->text, 0.92f), e->text, strlen(e->text), 0, 0.92f, EXD_C_TEXT, 0);
                y += e->h + 0.6f;
            }
        }
        if (np > 0) {   /* the arrow of time under the periods */
            float a[4];
            a[0] = -0.4f; a[1] = sec_h + per_h + 0.7f; a[2] = x - gap + 0.8f; a[3] = a[1];
            dg_line(d, a, 2, EXD_C_LINE, 0, 0, EXD_H_ARROW);
        }
    }
    dg_finalize(d, 0.8f);
done:
    for (i = 0; i < np; i++) { for (k = 0; k < p[i].nev; k++) free(p[i].ev[k].text); free(p[i].ev); free(p[i].text); }
    for (i = 0; i < ns; i++) free(sec[i]);
    free(p); free(sec);
    return d->has_err ? -1 : 0;
}
