#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "exhaust_fuzzy.h"
#include "exhaust_nfc.h"
#include "exhaust_slash.h"

/* ---- fuzzy matching ---- */

/* The characters of a string, case folded, so that É and é are one character: ASCII is lower-cased, anything else goes through the name key (NFC and full
 * case folding: the rule links use). A byte that is not valid UTF-8 is a character of its own. Matching whole characters and not bytes also keeps a query
 * from matching half of one. */
static size_t fold_chars(const char *s, uint32_t *buf, size_t cap, uint32_t **out) {
    size_t n = strlen(s), i, k = 0;
    int ascii = 1;
    char *key = NULL;
    const unsigned char *p;
    uint32_t *v;
    for (i = 0; i < n; i++) if ((unsigned char)s[i] >= 0x80) { ascii = 0; break; }
    if (!ascii) { key = ex_name_key(s, n); if (key) { s = key; n = strlen(key); } }
    v = n + 1 <= cap ? buf : malloc((n + 1) * sizeof *v);           /* names are short: no allocation for them (the quick switcher scores every note on each key) */
    *out = v;
    if (!v) { free(key); return 0; }
    p = (const unsigned char *)s;
    for (i = 0; i < n;) {
        unsigned c = p[i];
        size_t l = 1, j;
        uint32_t cp;
        if (c < 0x80) cp = c >= 'A' && c <= 'Z' ? c + 32u : c;
        else {
            l = c >= 0xF0 && c < 0xF8 ? 4 : c >= 0xE0 && c < 0xF0 ? 3 : c >= 0xC2 && c < 0xE0 ? 2 : 0;
            cp = 0;
            if (l && i + l <= n) {
                cp = c & (0xFFu >> (l + 1));
                for (j = 1; j < l && (p[i + j] & 0xC0) == 0x80; j++) cp = (cp << 6) | (p[i + j] & 0x3Fu);
                if (j < l) l = 0;
            } else l = 0;
            if (!l) { cp = 0x110000u + c; l = 1; }
        }
        v[k++] = cp;
        i += l;
    }
    free(key);
    return k;
}

static int word_start(const uint32_t *t, size_t i) {
    if (i == 0) return 1;
    return t[i - 1] == ' ' || t[i - 1] == '-' || t[i - 1] == '_' || t[i - 1] == ':' || t[i - 1] == '/' || t[i - 1] == '.';
}

/* Whether q[qi..] is a subsequence of t[ti..]. */
static int tail_fits(const uint32_t *q, size_t qn, size_t qi, const uint32_t *t, size_t tn, size_t ti) {
    for (; qi < qn; qi++) {
        while (ti < tn && t[ti] != q[qi]) ti++;
        if (ti >= tn) return 0;
        ti++;
    }
    return 1;
}

static int fuzzy_chars(const uint32_t *q, size_t qn, const uint32_t *t, size_t tn) {
    size_t qi, ti = 0, prev = (size_t)-1, first = 0;
    int score = 0;
    if (!tail_fits(q, qn, 0, t, tn, 0)) return -1;
    for (qi = 0; qi < qn; qi++) {
        size_t found = (size_t)-1, k;
        for (k = ti; k < tn; k++)                                   /* prefer the start of a word, or the character right after the last, if the rest of the query still fits after it */
            if (t[k] == q[qi] && (word_start(t, k) || (prev != (size_t)-1 && k == prev + 1)) && tail_fits(q, qn, qi + 1, t, tn, k + 1)) { found = k; break; }
        if (found == (size_t)-1)
            for (k = ti; k < tn; k++) if (t[k] == q[qi]) { found = k; break; }
        if (found == (size_t)-1) return -1;
        if (qi == 0) first = found;
        score += 10;
        if (word_start(t, found)) score += 20;
        if (prev != (size_t)-1 && found == prev + 1) score += 15;
        prev = found;
        ti = found + 1;
    }
    score -= (int)(first > 10 ? 10 : first);
    {   /* the whole query as one piece of the text */
        size_t k;
        for (k = 0; k + qn <= tn; k++) {
            size_t j;
            for (j = 0; j < qn; j++) if (t[k + j] != q[j]) break;
            if (j == qn) { score += 30; if (k == 0) score += 20; break; }
        }
    }
    return score < 0 ? 0 : score;
}

int ex_fuzzy_score(const char *query, const char *text) {
    uint32_t qbuf[64], tbuf[320], *q = NULL, *t = NULL;
    size_t qn, tn;
    int score;
    if (!query[0]) return 0;
    qn = fold_chars(query, qbuf, sizeof qbuf / sizeof *qbuf, &q);
    tn = fold_chars(text, tbuf, sizeof tbuf / sizeof *tbuf, &t);
    score = q && t ? fuzzy_chars(q, qn, t, tn) : -1;
    if (q != qbuf) free(q);
    if (t != tbuf) free(t);
    return score;
}

/* ---- the menu ---- */

struct ExSlashMenu {
    ExCommands *commands;
    char query[128];
    ExSlashItem *items;
    size_t n, cap, selected;
    size_t *all;               /* indexes in the command table of the editor commands, in table order */
    size_t nall;
};

static void rebuild(ExSlashMenu *m) {
    size_t i, k;
    m->n = 0;
    for (i = 0; i < m->nall; i++) {
        const ExCommandDef *d = ex_commands_at(m->commands, m->all[i]);
        int score = ex_fuzzy_score(m->query, d->name);
        if (score < 0) continue;
        m->items[m->n].id = d->id;
        m->items[m->n].name = d->name;
        m->items[m->n].available = ex_commands_available(m->commands, d->id);
        m->items[m->n].score = score;
        m->n++;
    }
    if (m->query[0]) {                                      /* best first; the sort is stable, so ties stay in table order */
        for (i = 1; i < m->n; i++) {
            ExSlashItem it = m->items[i];
            for (k = i; k > 0 && m->items[k - 1].score < it.score; k--) m->items[k] = m->items[k - 1];
            m->items[k] = it;
        }
    }
    m->selected = 0;
}

ExSlashMenu *ex_slash_create(ExCommands *commands) {
    ExSlashMenu *m = calloc(1, sizeof *m);
    size_t i, total;
    if (!m) return NULL;
    m->commands = commands;
    total = ex_commands_count(commands);
    m->all = malloc((total ? total : 1) * sizeof *m->all);
    m->items = malloc((total ? total : 1) * sizeof *m->items);
    if (!m->all || !m->items) { ex_slash_free(m); return NULL; }
    for (i = 0; i < total; i++) if (ex_commands_at(commands, i)->editor) m->all[m->nall++] = i;
    m->cap = total;
    rebuild(m);
    return m;
}

void ex_slash_free(ExSlashMenu *m) {
    if (!m) return;
    free(m->all);
    free(m->items);
    free(m);
}

void ex_slash_set_query(ExSlashMenu *m, const char *query) {
    size_t n = strlen(query);
    if (n >= sizeof m->query) n = sizeof m->query - 1;
    memcpy(m->query, query, n);
    m->query[n] = 0;
    rebuild(m);
}

const char *ex_slash_query(const ExSlashMenu *m) { return m->query; }
size_t ex_slash_count(const ExSlashMenu *m) { return m->n; }
const ExSlashItem *ex_slash_item(const ExSlashMenu *m, size_t i) { return i < m->n ? &m->items[i] : NULL; }
size_t ex_slash_selected(const ExSlashMenu *m) { return m->selected; }
void ex_slash_select(ExSlashMenu *m, size_t i) { if (i < m->n) m->selected = i; }

void ex_slash_move(ExSlashMenu *m, int delta) {
    long s;
    if (!m->n) return;
    s = ((long)m->selected + delta) % (long)m->n;
    if (s < 0) s += (long)m->n;
    m->selected = (size_t)s;
}

int ex_slash_run(ExSlashMenu *m) {
    if (!m->n) return -1;
    return ex_commands_run(m->commands, m->items[m->selected].id);
}
