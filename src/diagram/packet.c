/* Mermaid packet diagrams (2026-12-07): `packet` or `packet-beta`, `title`, then fields `0-15: "Source Port"`, `16: "Flag"` or `+8: "Next"` (the next
 * 8 bits). Fields must follow each other without a gap, as Mermaid requires. The config keys `packet.bitsPerRow` (32) and `packet.showBits` (true)
 * are read. Rows of bitsPerRow bits; a field that runs past the end of a row goes on in the next; the first and last bit numbers stand above each
 * piece. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "diagram_internal.h"

#define PK_MAX_FIELDS 1000
#define PK_MAX_BITS 65536

static int read_uint(const char *s, size_t n, size_t *p, long *v) {
    size_t i = *p;
    long x = 0;
    if (i >= n || s[i] < '0' || s[i] > '9') return 0;
    while (i < n && s[i] >= '0' && s[i] <= '9') { x = x * 10 + (s[i] - '0'); if (x > PK_MAX_BITS) return 0; i++; }
    *v = x; *p = i;
    return 1;
}

int dg_packet(ExDiagram *d, DgLines *L) {
    const char *line;
    size_t ln;
    long next = 0, bpr = 32;
    int show = 1, nf = 0;
    char *cfg, *title = NULL;
    const float BW = 2.0f, RH = 2.0f;   /* a bit's width and a row's height */
    float bits_h;
    if ((cfg = dg_config(d, "bitsPerRow")) != NULL) { long v = atol(cfg); if (v >= 1 && v <= 256) bpr = v; free(cfg); }
    if ((cfg = dg_config(d, "showBits")) != NULL) { show = strcmp(cfg, "false") != 0; free(cfg); }
    bits_h = show ? 0.9f : 0.0f;
    while (!d->has_err && dg_next_line(L, &line, &ln)) {
        size_t p = 0;
        long a, b;
        char *lab;
        if (ln >= 5 && !strncmp(line, "title", 5) && (ln == 5 || line[5] == ' ')) { free(title); title = dg_clean_label(line + 5, ln - 5); continue; }
        if ((ln >= 8 && (!strncmp(line, "accTitle", 8) || !strncmp(line, "accDescr", 8)))) continue;
        if (line[0] == '+') {
            p = 1;
            if (!read_uint(line, ln, &p, &b) || b < 1) { dg_fail(d, "+ needs a number of bits above 0: %.*s", (int)(ln > 30 ? 30 : ln), line); break; }
            a = next; b = next + b - 1;
        } else {
            if (!read_uint(line, ln, &p, &a)) { dg_fail(d, "unknown line: %.*s", (int)(ln > 30 ? 30 : ln), line); break; }
            b = a;
            if (p < ln && line[p] == '-') { p++; if (!read_uint(line, ln, &p, &b)) { dg_fail(d, "a field is `start-end: \"name\"`"); break; } }
            if (b < a) { dg_fail(d, "the field %ld-%ld ends before it starts", a, b); break; }
            if (a != next) { dg_fail(d, "the field %ld-%ld does not follow the one before; it should start at %ld", a, b, next); break; }
        }
        if (b >= PK_MAX_BITS) { dg_fail(d, "more than %d bits", PK_MAX_BITS); break; }
        while (p < ln && line[p] == ' ') p++;
        if (p >= ln || line[p] != ':') { dg_fail(d, "a colon and a name in quotes were expected: %.*s", (int)(ln > 30 ? 30 : ln), line); break; }
        p++;
        while (p < ln && line[p] == ' ') p++;
        if (p >= ln || line[p] != '"' || line[ln - 1] != '"' || ln - p < 2) { dg_fail(d, "the name of a field is in quotes: %.*s", (int)(ln > 30 ? 30 : ln), line); break; }
        if (++nf > PK_MAX_FIELDS) { dg_fail(d, "more than %d fields", PK_MAX_FIELDS); break; }
        lab = dg_clean_label(line + p, ln - p);
        if (!lab) { dg_fail(d, "out of memory"); break; }
        {   /* the pieces of the field, one for each row it touches */
            long s = a;
            while (s <= b) {
                long row = s / bpr, e = (row + 1) * bpr - 1 < b ? (row + 1) * bpr - 1 : b;
                float x = (float)(s % bpr) * BW, y = (float)row * (RH + bits_h + 0.3f) + bits_h, w = (float)(e - s + 1) * BW;
                float tw;
                dg_box(d, EXD_RECT, x + 0.05f, y, w - 0.1f, RH, EXD_C_NODE_FILL, EXD_C_NODE_STROKE);
                dg_text_size(d, lab, strlen(lab), 0.75f, &tw, NULL);
                {
                    char *shown = tw > w - 0.2f ? dg_wrap(d, lab, 0.75f, w - 0.2f) : NULL;
                    const char *txt = shown ? shown : lab;
                    dg_label(d, x + w / 2.0f, dg_first_line_y(y + RH / 2.0f, txt, 0.75f), txt, strlen(txt), 0, 0.75f, EXD_C_TEXT, 0);
                    free(shown);
                }
                if (show) {
                    char num[24];
                    snprintf(num, sizeof num, "%ld", s);
                    if (e == s) dg_label(d, x + w / 2.0f, y - 0.4f, num, strlen(num), 0, 0.6f, EXD_C_MUTED, 0);
                    else {
                        dg_label(d, x + 0.15f, y - 0.4f, num, strlen(num), 1, 0.6f, EXD_C_MUTED, 0);
                        snprintf(num, sizeof num, "%ld", e);
                        dg_label(d, x + w - 0.15f, y - 0.4f, num, strlen(num), 2, 0.6f, EXD_C_MUTED, 0);
                    }
                }
                s = e + 1;
            }
        }
        free(lab);
        next = b + 1;
    }
    if (!d->has_err && nf == 0) dg_fail(d, "a packet diagram needs at least one field");
    if (!d->has_err) {
        if (title) { free(d->title); d->title = title; title = NULL; }
        dg_finalize(d, 0.8f);
    }
    free(title);
    return d->has_err ? -1 : 0;
}
