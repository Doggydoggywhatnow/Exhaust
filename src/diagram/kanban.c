/* Mermaid kanban boards (2026-12-07): `kanban`, then columns at the outer indentation and their cards indented under them. A column or card is
 * `id[Text]`, `[Text]` or `Text`; a card may end with `@{ ticket: MC-1, assigned: 'name', priority: 'High' }` (priority: Very High, High, Low,
 * Very Low). The config key `kanban.ticketBaseUrl` makes a ticket a link (#TICKET# is replaced by the ticket). Columns stand side by side on a
 * panel each, their name on top; a card is a rounded box with its text wrapped, the ticket under it on the left and the person on the right, and a
 * bar on its left in the color of its priority. */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "diagram_internal.h"

#define KB_MAX 1000

typedef struct KItem { char *text, *ticket, *assigned; int prio, col; } KItem;   /* prio: 0 none, 1 very high, 2 high, 3 low, 4 very low; col -1: a column */

/* the value of `key:` in a @{ } block: quoted or up to the next comma or }; malloc'ed or NULL */
static char *meta(const char *s, size_t n, const char *key) {
    size_t kl = strlen(key), i;
    for (i = 0; i + kl < n; i++) {
        size_t p, e;
        if (strncmp(s + i, key, kl) || (i > 0 && (isalnum((unsigned char)s[i - 1]) || s[i - 1] == '_'))) continue;
        p = i + kl;
        while (p < n && s[p] == ' ') p++;
        if (p >= n || s[p] != ':') continue;
        p++;
        while (p < n && s[p] == ' ') p++;
        if (p < n && (s[p] == '\'' || s[p] == '"')) {
            char q = s[p++];
            e = p;
            while (e < n && s[e] != q) e++;
            return dg_strndup(s + p, e - p);
        }
        e = p;
        while (e < n && s[e] != ',' && s[e] != '}') e++;
        while (e > p && s[e - 1] == ' ') e--;
        return dg_strndup(s + p, e - p);
    }
    return NULL;
}

static int prio_of(const char *v) {
    static const char *const names[] = { "very high", "high", "low", "very low" };
    int i;
    size_t k;
    char low[16];
    if (!v) return 0;
    for (k = 0; v[k] && k + 1 < sizeof low; k++) low[k] = (char)tolower((unsigned char)v[k]);
    low[k] = 0;
    for (i = 0; i < 4; i++) if (!strcmp(low, names[i])) return i + 1;
    return 0;
}

/* the text of a node: `id[Text]` (any bracket shape), `[Text]` or a plain word or phrase; malloc'ed */
static char *node_text(const char *s, size_t n) {
    size_t i = 0;
    while (i < n && s[i] != '[' && s[i] != '(' && s[i] != '{' && s[i] != '>') i++;
    if (i < n) {
        char open = s[i], close = open == '[' ? ']' : open == '(' ? ')' : open == '{' ? '}' : ']';
        size_t st = i, e = n;
        while (st < n && s[st] == open) st++;
        while (e > st && (s[e - 1] == close || s[e - 1] == ')' || s[e - 1] == ']')) e--;
        if (e > st) return dg_clean_label(s + st, e - st);
    }
    return dg_clean_label(s, n);
}

int dg_kanban(ExDiagram *d, DgLines *L) {
    KItem *it = NULL;
    int n = 0, cap = 0, i, j, col_indent = -1, ncol = 0, cur = -1;
    const char *line;
    size_t ln;
    char *url = dg_config(d, "ticketBaseUrl");
    const float CW = 12.5f, GAP = 0.8f, PADX = 0.6f;
    while (!d->has_err && dg_next_line(L, &line, &ln)) {
        int ind = dg_indent(L, line);
        size_t body = ln, at;
        KItem k;
        memset(&k, 0, sizeof k);
        if (ln >= 6 && !strncmp(line, "kanban", 6) && ln == 6) continue;
        if (ln >= 8 && (!strncmp(line, "accTitle", 8) || !strncmp(line, "accDescr", 8))) continue;
        for (at = 0; at + 1 < ln; at++) if (line[at] == '@' && line[at + 1] == '{') break;
        if (at + 1 < ln) {
            const char *m = line + at + 2;
            size_t mn = ln - at - 2;
            if (!memchr(m, '}', mn)) { dg_fail(d, "a @{ block is not closed with }"); break; }
            body = at;
            k.ticket = meta(m, mn, "ticket"); k.assigned = meta(m, mn, "assigned");
            { char *pr = meta(m, mn, "priority"); k.prio = prio_of(pr); free(pr); }
        }
        while (body && line[body - 1] == ' ') body--;
        k.text = node_text(line, body);
        if (!k.text) { dg_fail(d, "out of memory"); free(k.ticket); free(k.assigned); break; }
        if (col_indent < 0 || ind <= col_indent) { col_indent = ind; k.col = -1; cur = ncol++; }
        else k.col = cur;
        if (n >= KB_MAX) { dg_fail(d, "more than %d columns and cards", KB_MAX); free(k.text); free(k.ticket); free(k.assigned); break; }
        if (n == cap) { int nc = cap ? cap * 2 : 16; KItem *t = realloc(it, (size_t)nc * sizeof *t); if (!t) { dg_fail(d, "out of memory"); free(k.text); free(k.ticket); free(k.assigned); break; } it = t; cap = nc; }
        it[n++] = k;
    }
    if (!d->has_err && ncol == 0) d->w = d->h = 2.0f;
    if (d->has_err || ncol == 0) goto done;
    {
        float *colh = calloc((size_t)ncol, sizeof *colh), maxh = 0;
        size_t *panel = calloc((size_t)ncol, sizeof *panel);
        int c = -1;
        if (!colh || !panel) { free(colh); free(panel); dg_fail(d, "out of memory"); goto done; }
        for (i = 0; i < n; i++) {
            float x;
            if (it[i].col < 0) {   /* a column: its panel (sized at the end) and its name */
                char *wr = dg_wrap(d, it[i].text, 1.0f, CW - 2 * PADX);
                float th;
                c++;
                x = (float)c * (CW + GAP);
                panel[c] = d->n;
                dg_box(d, EXD_ROUND, x, 0, CW, 1, EXD_C_PANEL, EXD_C_NONE);
                if (!wr) { dg_fail(d, "out of memory"); break; }
                dg_text_size(d, wr, strlen(wr), 1.0f, NULL, &th);
                dg_label(d, x + CW / 2.0f, dg_first_line_y(0.5f + th / 2.0f, wr, 1.0f), wr, strlen(wr), 0, 1.0f, EXD_C_TEXT, 1);
                free(wr);
                colh[c] = th + 1.0f;
                continue;
            }
            x = (float)c * (CW + GAP) + PADX;
            {
                float cw = CW - 2 * PADX, th, y = colh[c], h;
                char *wr = dg_wrap(d, it[i].text, 0.9f, cw - 1.4f);
                size_t box;
                if (!wr) { dg_fail(d, "out of memory"); break; }
                dg_text_size(d, wr, strlen(wr), 0.9f, NULL, &th);
                h = th + 1.0f + ((it[i].ticket || it[i].assigned) ? 1.2f : 0.0f);
                box = d->n;
                dg_box(d, EXD_ROUND, x, y, cw, h, EXD_C_NODE_FILL, EXD_C_NODE_STROKE);
                if (it[i].prio) {
                    static const int prio_cat[5] = { 0, 4, 3, 0, 6 };   /* red, orange, blue, teal */
                    dg_box(d, EXD_RECT, x + 0.15f, y + 0.3f, 0.25f, h - 0.6f, EXD_C_CAT + prio_cat[it[i].prio], EXD_C_CAT + prio_cat[it[i].prio]);
                }
                dg_label(d, x + 0.8f, dg_first_line_y(y + 0.5f + th / 2.0f, wr, 0.9f), wr, strlen(wr), 1, 0.9f, EXD_C_TEXT, 0);
                free(wr);
                if (it[i].ticket) {
                    dg_label(d, x + 0.8f, y + h - 0.75f, it[i].ticket, strlen(it[i].ticket), 1, 0.75f, url ? EXD_C_LINK : EXD_C_MUTED, 0);
                    if (url) {   /* the ticket's address: #TICKET# replaced */
                        const char *ph = strstr(url, "#TICKET#");
                        size_t ul = strlen(url) + strlen(it[i].ticket) + 1;
                        char *addr = malloc(ul);
                        if (addr) {
                            if (ph) snprintf(addr, ul, "%.*s%s%s", (int)(ph - url), url, it[i].ticket, ph + 8);
                            else snprintf(addr, ul, "%s%s", url, it[i].ticket);
                            dg_add_link(d, box, addr, strlen(addr), 1);
                            free(addr);
                        }
                    }
                }
                if (it[i].assigned) {
                    dg_label(d, x + cw - 0.6f, y + h - 0.75f, it[i].assigned, strlen(it[i].assigned), 2, 0.75f, EXD_C_MUTED, 0);
                }
                colh[c] = y + h + 0.5f;
            }
        }
        for (j = 0; j < ncol; j++) if (colh[j] > maxh) maxh = colh[j];
        if (!d->has_err) for (j = 0; j < ncol; j++) d->items[panel[j]].h = maxh + 0.2f;
        free(colh); free(panel);
    }
    if (!d->has_err) dg_finalize(d, 0.8f);
done:
    for (i = 0; i < n; i++) { free(it[i].text); free(it[i].ticket); free(it[i].assigned); }
    free(it); free(url);
    return d->has_err ? -1 : 0;
}
