/* Mermaid user journeys (2026-12-07): `journey`, `title`, `section Name`, then tasks `Name: score: Actor, Actor` (score 0 to 5, higher is happier).
 * Tasks are boxes in a row under their section's band, in the section's color, with a dot for each actor (the actor's color, listed on the left); under
 * each task a face sits higher the happier the score (a smile, a straight mouth or a frown, the score inside it), and a dashed line joins the faces. */
#include <stdlib.h>
#include <string.h>

#include "diagram_internal.h"

typedef struct JTask { char *text; int score, sec; unsigned actors; float x, w; } JTask;   /* actors: a bit for each actor */

int dg_journey(ExDiagram *d, DgLines *L) {
    JTask *t = NULL;
    char **sec = NULL, *actor[32];
    int nt = 0, capt = 0, ns = 0, na = 0, i, k;
    const char *line;
    size_t ln;
    while (!d->has_err && dg_next_line(L, &line, &ln)) {
        if (ln >= 5 && !strncmp(line, "title", 5) && (ln == 5 || line[5] == ' ')) { free(d->title); d->title = dg_clean_label(line + 5, ln - 5); continue; }
        if (ln >= 8 && (!strncmp(line, "accTitle", 8) || !strncmp(line, "accDescr", 8))) continue;
        if (ln >= 7 && !strncmp(line, "section", 7) && (ln == 7 || line[7] == ' ')) {
            char **s2;
            if (ns >= 100) { dg_fail(d, "more than 100 sections"); break; }
            s2 = realloc(sec, (size_t)(ns + 1) * sizeof *s2);
            if (!s2) { dg_fail(d, "out of memory"); break; }
            sec = s2; sec[ns++] = dg_clean_label(line + 7, ln - 7);
            continue;
        }
        {
            size_t c1 = 0, c2, e;
            double v;
            char num[32];
            while (c1 < ln && line[c1] != ':') c1++;
            if (c1 >= ln) { dg_fail(d, "a task is `Name: score: actors`: %.*s", (int)(ln > 30 ? 30 : ln), line); break; }
            c2 = c1 + 1;
            while (c2 < ln && line[c2] != ':') c2++;
            if (c2 - c1 - 1 >= sizeof num) { dg_fail(d, "a task's score is a number from 0 to 5"); break; }
            memcpy(num, line + c1 + 1, c2 - c1 - 1); num[c2 - c1 - 1] = 0;
            if (!dg_parse_number(num, &v) || v < 0 || v > 5) { dg_fail(d, "a task's score is a number from 0 to 5: %.*s", (int)(ln > 30 ? 30 : ln), line); break; }
            if (nt >= 300) { dg_fail(d, "more than 300 tasks"); break; }
            if (nt == capt) { int nc = capt ? capt * 2 : 8; JTask *tt = realloc(t, (size_t)nc * sizeof *tt); if (!tt) { dg_fail(d, "out of memory"); break; } t = tt; capt = nc; }
            e = c1;
            while (e > 0 && line[e - 1] == ' ') e--;
            t[nt].text = dg_clean_label(line, e);
            t[nt].score = (int)(v + 0.5); t[nt].sec = ns - 1; t[nt].actors = 0;
            {
                size_t a = c2 + 1;
                while (a < ln) {
                    size_t b = a, s0, s1;
                    while (b < ln && line[b] != ',') b++;
                    s0 = a; s1 = b;
                    while (s0 < s1 && line[s0] == ' ') s0++;
                    while (s1 > s0 && line[s1 - 1] == ' ') s1--;
                    if (s1 > s0) {
                        for (k = 0; k < na; k++) if (strlen(actor[k]) == s1 - s0 && !strncmp(actor[k], line + s0, s1 - s0)) break;
                        if (k == na && na < 32) { actor[na] = dg_strndup(line + s0, s1 - s0); if (actor[na]) na++; else k = 32; }
                        if (k < 32 && k < na) t[nt].actors |= 1u << k;
                    }
                    a = b + 1;
                }
            }
            nt++;
        }
    }
    if (!d->has_err && nt == 0 && !d->title) dg_fail(d, "the journey is empty");
    if (d->has_err) goto done;
    {
        const float gap = 0.6f, task_h = 3.2f, face_r = 1.0f, legend_x = 0;
        float x, legend_w = 0, sec_h = ns ? 2.0f : 0.0f, task_y = sec_h, face_top = sec_h + task_h + 1.2f, face_span = 6.0f, prev[2] = {0, 0};
        for (k = 0; k < na; k++) {   /* the actors, on the left */
            float tw, th;
            dg_text_size(d, actor[k], strlen(actor[k]), 0.92f, &tw, &th);
            if (tw + 1.4f > legend_w) legend_w = tw + 1.4f;
            dg_box(d, EXD_ELLIPSE, legend_x, sec_h + 0.4f + (float)k * 1.4f, 0.8f, 0.8f, EXD_C_CAT + k % 13, EXD_C_CAT + k % 13);
            dg_label(d, legend_x + 1.2f, sec_h + 0.8f + (float)k * 1.4f, actor[k], strlen(actor[k]), 1, 0.92f, EXD_C_TEXT, 0);
        }
        x = na ? legend_w + 1.6f : 0.0f;
        for (i = 0; i < nt; i++) {
            float tw, th;
            dg_text_size(d, t[i].text, strlen(t[i].text), 0.92f, &tw, &th);
            t[i].w = tw + 1.4f < 7.0f ? 7.0f : tw + 1.4f;
            t[i].x = x; x += t[i].w + gap;
        }
        for (k = 0; k < ns; k++) {
            float x0 = 1e9f, x1 = -1e9f;
            int any = 0;
            size_t ti;
            for (i = 0; i < nt; i++) if (t[i].sec == k) { if (t[i].x < x0) x0 = t[i].x; if (t[i].x + t[i].w > x1) x1 = t[i].x + t[i].w; any = 1; }
            if (!any) continue;
            dg_box(d, EXD_ROUND, x0, 0, x1 - x0, sec_h - 0.4f, EXD_C_CAT + k % 13, EXD_C_CAT + k % 13);
            ti = d->n;
            dg_label(d, (x0 + x1) / 2.0f, dg_first_line_y((sec_h - 0.4f) / 2.0f, sec[k], 0.95f), sec[k], strlen(sec[k]), 0, 0.95f, EXD_C_BEST, 1);
            if (ti < d->n) d->items[ti].fill = (uint8_t)(EXD_C_CAT + k % 13);
        }
        for (i = 0; i < nt; i++) {
            int color = EXD_C_CAT + (t[i].sec >= 0 ? t[i].sec : 0) % 13, a, nd = 0;
            float cx = t[i].x + t[i].w / 2.0f, fy = face_top + (5.0f - (float)t[i].score) / 5.0f * face_span, q[4];
            size_t ti;
            char sc[4];
            q[0] = cx; q[1] = task_y + task_h; q[2] = cx; q[3] = face_top + face_span + face_r * 2.0f;
            dg_line(d, q, 2, EXD_C_LINE, 2, 0, 0);
            dg_box(d, EXD_ROUND, t[i].x, task_y, t[i].w, task_h, color, color);
            ti = d->n;
            dg_label(d, cx, dg_first_line_y(task_y + task_h / 2.0f + 0.3f, t[i].text, 0.92f), t[i].text, strlen(t[i].text), 0, 0.92f, EXD_C_BEST, 0);
            if (ti < d->n) d->items[ti].fill = (uint8_t)color;
            for (a = 0; a < na; a++) if (t[i].actors & (1u << a)) {   /* the actors' dots along the top of the task */
                dg_box(d, EXD_ELLIPSE, t[i].x + 0.4f + (float)nd * 0.9f, task_y + 0.3f, 0.7f, 0.7f, EXD_C_CAT + a % 13, EXD_C_NODE_STROKE);
                nd++;
            }
            /* the face: a circle, the eyes, the mouth (a smile from 4, a frown up to 2) and the score */
            dg_box(d, EXD_ELLIPSE, cx - face_r, fy, 2 * face_r, 2 * face_r, t[i].score >= 4 ? EXD_C_CAT + 1 : t[i].score <= 2 ? EXD_C_CAT + 4 : EXD_C_CAT + 2, EXD_C_NODE_STROKE);
            {
                float m[6], my = fy + face_r * 1.35f, curve = t[i].score >= 4 ? 0.3f : t[i].score <= 2 ? -0.3f : 0.0f;
                m[0] = cx - 0.45f; m[1] = my - curve; m[2] = cx; m[3] = my + curve; m[4] = cx + 0.45f; m[5] = my - curve;
                dg_line(d, m, 3, EXD_C_NODE_STROKE, 0, 0, 0);
                dg_box(d, EXD_ELLIPSE, cx - 0.45f, fy + 0.5f, 0.22f, 0.22f, EXD_C_NODE_STROKE, EXD_C_NODE_STROKE);
                dg_box(d, EXD_ELLIPSE, cx + 0.23f, fy + 0.5f, 0.22f, 0.22f, EXD_C_NODE_STROKE, EXD_C_NODE_STROKE);
            }
            sc[0] = (char)('0' + t[i].score); sc[1] = 0;
            dg_label(d, cx + face_r + 0.5f, fy + face_r, sc, 1, 1, 0.85f, EXD_C_MUTED, 0);
            if (i > 0) { float j[4]; j[0] = prev[0]; j[1] = prev[1]; j[2] = cx - face_r; j[3] = fy + face_r; dg_line(d, j, 2, EXD_C_MUTED, 1, 0, 0); }
            prev[0] = cx + face_r; prev[1] = fy + face_r;
        }
    }
    dg_finalize(d, 0.8f);
done:
    for (i = 0; i < nt; i++) free(t[i].text);
    for (i = 0; i < ns; i++) free(sec[i]);
    for (i = 0; i < na; i++) free(actor[i]);
    free(t); free(sec);
    return d->has_err ? -1 : 0;
}
