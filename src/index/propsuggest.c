/* Suggestions for properties (W6e): see include/exhaust_propsuggest.h. */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "exhaust_nfc.h"
#include "exhaust_propsuggest.h"
#include "exhaust_props.h"
#include "index_internal.h"
#include "store_internal.h"

#define MAX_VALUES 60
#define SMALL_VOCABULARY 12
#define MAX_VALUE_LEN 120

static int lower(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
static int ci_equal(const char *a, const char *b) {
    for (; *a && *b; a++, b++) if (lower((unsigned char)*a) != lower((unsigned char)*b)) return 0;
    return *a == *b;
}
static int ci_cmp(const char *a, const char *b) {
    for (; *a && *b; a++, b++) { int x = lower((unsigned char)*a), y = lower((unsigned char)*b); if (x != y) return x < y ? -1 : 1; }
    return (unsigned char)*a == (unsigned char)*b ? 0 : *a ? 1 : -1;
}
/* Where `needle` is in `hay` (blind to ASCII case), or -1. */
static long ci_find(const char *hay, const char *needle) {
    size_t n = strlen(needle), i, h = strlen(hay);
    if (!n) return 0;
    for (i = 0; i + n <= h; i++) { size_t k; for (k = 0; k < n && lower((unsigned char)hay[i + k]) == lower((unsigned char)needle[k]); k++) {} if (k == n) return (long)i; }
    return -1;
}

static int ascii(const char *s) { for (; *s; s++) if ((unsigned char)*s >= 0x80) return 0; return 1; }
/* ci_find, blind to case and accents beyond ASCII too (ISSUES 114f): 0 at the start, 1 inside, -1 not found. */
static long key_find(const char *hay, const char *needle) {
    char *h, *n, *at;
    long r;
    if (ascii(hay) && ascii(needle)) { r = ci_find(hay, needle); return r < 0 ? -1 : r > 0; }
    h = ex_search_key(hay, strlen(hay)); n = ex_search_key(needle, strlen(needle));
    at = h && n ? strstr(h, n) : NULL;
    r = !at ? -1 : at != h;
    free(h); free(n);
    return r;
}

typedef struct Tuple { size_t name; char *text; long count; } Tuple;
static int tuple_cmp(const void *a, const void *b) {
    const Tuple *x = a, *y = b;
    int c;
    if (x->name != y->name) return x->name < y->name ? -1 : 1;
    c = ci_cmp(x->text, y->text);
    return c ? c : strcmp(x->text, y->text);
}
static int value_cmp(const void *a, const void *b) {
    const ExPropValue *x = a, *y = b;
    if (x->count != y->count) return x->count > y->count ? -1 : 1;
    return ci_cmp(x->text, y->text);
}
typedef struct Key { char *key; size_t idx; } Key;
static int key_cmp(const void *a, const void *b) { return strcmp(((const Key *)a)->key, ((const Key *)b)->key); }

static char *dupn(const char *s, size_t n) { char *o = malloc(n + 1); if (o) { memcpy(o, s, n); o[n] = 0; } return o; }

static int tuple_add(Tuple **v, size_t *n, size_t *cap, size_t name, const char *text, size_t len, long count) {
    if (!len || len > MAX_VALUE_LEN) return 0;
    if (*n == *cap) { size_t nc = *cap ? *cap * 2 : 256; Tuple *nv = realloc(*v, nc * sizeof **v); if (!nv) return -1; *v = nv; *cap = nc; }
    (*v)[*n].text = dupn(text, len);
    if (!(*v)[*n].text) return -1;
    (*v)[*n].name = name; (*v)[*n].count = count;
    (*n)++;
    return 0;
}

void ex_propsuggest_free(ExPropSuggest *s) {
    size_t i, k;
    if (!s) return;
    for (i = 0; i < s->n; i++) {
        for (k = 0; k < s->names[i].nvalues; k++) free(s->names[i].values[k].text);
        free(s->names[i].values);
        free(s->names[i].name);
    }
    free(s->names);
    free(s);
}

static int is_tags_name(const char *name) { return ci_equal(name, "tags") || ci_equal(name, "tag"); }

ExPropSuggest *ex_propsuggest_load(ExIndex *r, const char *vault_root) {
    ExPropInfo *pi = NULL;
    size_t np = 0, i, nt = 0, capt = 0, g, k;
    ExPropSuggest *s;
    Key *keys;
    Tuple *tu = NULL;
    sqlite3_stmt *st;
    ExTagInfo *tags = NULL;
    size_t ntags = 0;
    if (ex_props_all(r, vault_root, &pi, &np) != 0) return NULL;
    s = calloc(1, sizeof *s);
    keys = calloc(np ? np : 1, sizeof *keys);
    if (!s || !keys) { free(s); free(keys); ex_props_all_free(pi, np); return NULL; }
    s->names = calloc(np ? np : 1, sizeof *s->names);
    if (!s->names) { free(s); free(keys); ex_props_all_free(pi, np); return NULL; }
    for (i = 0; i < np; i++) {
        s->names[i].name = ex_strdup(pi[i].name);
        s->names[i].type = pi[i].type;
        s->names[i].notes = pi[i].notes;
        keys[i].key = ex_name_key(pi[i].name, strlen(pi[i].name));
        keys[i].idx = i;
    }
    s->n = np;
    ex_props_all_free(pi, np);
    if (np > 1) qsort(keys, np, sizeof *keys, key_cmp);
    {   /* the spelling of a name that most notes use (ex_props_all gives the first in byte order, and a capital letter comes first) */
        long *best = calloc(np ? np : 1, sizeof *best);
        sqlite3_stmt *sp = best ? ex_db_prepare(r, "SELECT name_key, name, count(*) FROM props GROUP BY name_key, name") : NULL;
        while (sp && sqlite3_step(sp) == SQLITE_ROW) {
            Key probe, *hit;
            const char *key = (const char *)sqlite3_column_text(sp, 0), *nm = (const char *)sqlite3_column_text(sp, 1);
            long c = (long)sqlite3_column_int64(sp, 2);
            if (!key || !nm) continue;
            probe.key = (char *)key;
            hit = bsearch(&probe, keys, np, sizeof *keys, key_cmp);
            if (hit && c > best[hit->idx]) { char *copy = ex_strdup(nm); if (copy) { free(s->names[hit->idx].name); s->names[hit->idx].name = copy; best[hit->idx] = c; } }
        }
        if (sp) sqlite3_finalize(sp);
        free(best);
    }
    /* the values: each distinct (name, value) once with the notes that give it; a list is split into its items */
    st = ex_db_prepare(r, "SELECT name_key, type, value, count(*) FROM props WHERE type IN (0, 1, 6) AND value IS NOT NULL AND length(value) > 0 AND length(value) <= 4000 GROUP BY name_key, type, value");
    while (st && sqlite3_step(st) == SQLITE_ROW) {
        Key probe, *hit;
        const char *key = (const char *)sqlite3_column_text(st, 0), *val = (const char *)sqlite3_column_text(st, 2);
        int type = sqlite3_column_int(st, 1);
        long c = (long)sqlite3_column_int64(st, 3);
        if (!key || !val) continue;
        probe.key = (char *)key;
        hit = bsearch(&probe, keys, np, sizeof *keys, key_cmp);
        if (!hit || is_tags_name(s->names[hit->idx].name)) continue;                       /* the tags come from the tags table below */
        if (type == EX_PROP_LIST) {
            const char *a = val;
            for (;;) {
                const char *e = strchr(a, '\n');
                if (tuple_add(&tu, &nt, &capt, hit->idx, a, e ? (size_t)(e - a) : strlen(a), c) != 0) break;
                if (!e) break;
                a = e + 1;
            }
        } else tuple_add(&tu, &nt, &capt, hit->idx, val, strlen(val), c);
    }
    if (st) sqlite3_finalize(st);
    if (ex_tags_all(r, &tags, &ntags) == 0) {
        for (i = 0; i < np; i++)
            if (is_tags_name(s->names[i].name)) for (k = 0; k < ntags; k++) tuple_add(&tu, &nt, &capt, i, tags[k].tag, strlen(tags[k].tag), tags[k].notes);
        ex_tags_free(tags, ntags);
    }
    for (i = 0; i < np; i++) free(keys[i].key);
    free(keys);
    /* group by name and value (blind to case: the spelling used by most notes stays), keep the useful ones, most used first */
    if (nt) qsort(tu, nt, sizeof *tu, tuple_cmp);                              /* (qsort of nothing is told a null pointer: UBSan) */
    for (g = 0; g < nt;) {
        size_t name = tu[g].name, h = g, nv = 0, cap = 0, keep;
        ExPropValue *vals = NULL;
        while (h < nt && tu[h].name == name) {
            size_t z = h;
            long total = 0, best = -1;
            char *spell = NULL;
            while (z < nt && tu[z].name == name && ci_equal(tu[z].text, tu[h].text)) { total += tu[z].count; if (tu[z].count > best) { best = tu[z].count; spell = tu[z].text; } z++; }
            if (nv == cap) { size_t nc = cap ? cap * 2 : 16; ExPropValue *nvv = realloc(vals, nc * sizeof *nvv); if (!nvv) break; vals = nvv; cap = nc; }
            vals[nv].text = dupn(spell, strlen(spell));
            vals[nv].count = total;
            nv++;
            h = z;
        }
        if (nv > 1) qsort(vals, nv, sizeof *vals, value_cmp);
        keep = 0;
        for (k = 0; k < nv; k++) {
            if (keep < MAX_VALUES && (vals[k].count >= 2 || nv <= SMALL_VOCABULARY)) vals[keep++] = vals[k];
            else free(vals[k].text);
        }
        s->names[name].values = vals; s->names[name].nvalues = keep;
        if (!keep) { free(vals); s->names[name].values = NULL; }
        g = h;
    }
    for (i = 0; i < nt; i++) free(tu[i].text);
    free(tu);
    return s;
}

/* ---- questions, from memory ---- */
typedef struct Match { int rank; long count; const char *text; int type; } Match;
static int match_cmp(const void *a, const void *b) {
    const Match *x = a, *y = b;
    if (x->rank != y->rank) return x->rank < y->rank ? -1 : 1;
    if (x->count != y->count) return x->count > y->count ? -1 : 1;
    return ci_cmp(x->text, y->text);
}
static int skipped(const char *text, const char *const *skip, size_t nskip) { size_t i; for (i = 0; i < nskip; i++) if (skip[i] && ci_equal(skip[i], text)) return 1; return 0; }

static size_t collect(Match *m, size_t cap, const char *text, long count, int type, const char *query, const char *const *skip, size_t nskip, size_t n) {
    long at;
    if (n >= cap || skipped(text, skip, nskip)) return n;
    at = key_find(text, query ? query : "");
    if (at < 0) return n;
    m[n].rank = at == 0 ? 0 : 1; m[n].count = count; m[n].text = text; m[n].type = type;
    return n + 1;
}

static size_t emit(Match *m, size_t n, ExPropHit *out, size_t max) {
    size_t i;
    if (n > 1) qsort(m, n, sizeof *m, match_cmp);
    for (i = 0; i < n && i < max; i++) { snprintf(out[i].label, sizeof out[i].label, "%s", m[i].text); out[i].type = m[i].type; out[i].count = m[i].count; }
    return i < n ? i : n;
}

size_t ex_propsuggest_names(const ExPropSuggest *s, const char *query, const char *const *skip, size_t nskip, ExPropHit *out, size_t max) {
    Match *m;
    size_t i, n = 0;
    if (!s || !max) return 0;
    m = malloc((s->n ? s->n : 1) * sizeof *m);
    if (!m) return 0;
    for (i = 0; i < s->n; i++) n = collect(m, s->n, s->names[i].name, s->names[i].notes, s->names[i].type, query, skip, nskip, n);
    n = emit(m, n, out, max);
    free(m);
    return n;
}

size_t ex_propsuggest_values(const ExPropSuggest *s, const char *name, const char *query, const char *const *skip, size_t nskip, ExPropHit *out, size_t max) {
    Match *m;
    size_t i, k, n = 0;
    if (!s || !name || !max) return 0;
    for (i = 0; i < s->n; i++)
        if (ci_equal(s->names[i].name, name)) {
            const ExPropName *p = &s->names[i];
            m = malloc((p->nvalues ? p->nvalues : 1) * sizeof *m);
            if (!m) return 0;
            for (k = 0; k < p->nvalues; k++) n = collect(m, p->nvalues, p->values[k].text, p->values[k].count, p->type, query, skip, nskip, n);
            n = emit(m, n, out, max);
            free(m);
            return n;
        }
    return 0;
}

int ex_propsuggest_learn(ExPropSuggest *s, const char *name, int type, const char *value) {
    size_t i, k;
    ExPropName *p = NULL;
    const char *v = value ? value : "";
    if (!s || !name || !name[0]) return 0;
    for (i = 0; i < s->n; i++) if (ci_equal(s->names[i].name, name)) { p = &s->names[i]; break; }
    if (!p) {
        ExPropName *nn = realloc(s->names, (s->n + 1) * sizeof *nn);
        if (!nn) return -1;
        s->names = nn;
        p = &s->names[s->n];
        memset(p, 0, sizeof *p);
        if (!(p->name = dupn(name, strlen(name)))) return -1;
        p->type = type; p->notes = 1;
        s->n++;
    }
    while (*v) {   /* one value, or a list's items one a line */
        size_t len = strcspn(v, "\n"), a = 0, b = len;
        char *item;
        int known = 0;
        while (a < b && (v[a] == ' ' || v[a] == '\t')) a++;
        while (b > a && (v[b - 1] == ' ' || v[b - 1] == '\t' || v[b - 1] == '\r')) b--;
        if (b > a && b - a <= 120 && (item = dupn(v + a, b - a)) != NULL) {
            for (k = 0; k < p->nvalues; k++) if (ci_equal(p->values[k].text, item)) { known = 1; break; }
            if (known) free(item);
            else {
                ExPropValue *nv = realloc(p->values, (p->nvalues + 1) * sizeof *nv);
                if (!nv) { free(item); return -1; }
                p->values = nv;
                p->values[p->nvalues].text = item; p->values[p->nvalues].count = 1;
                p->nvalues++;
            }
        }
        v += len;
        if (*v == '\n') v++;
    }
    return 0;
}

int ex_propsuggest_type(const ExPropSuggest *s, const char *name) {
    size_t i;
    if (!s || !name) return -1;
    for (i = 0; i < s->n; i++) if (ci_equal(s->names[i].name, name)) return s->names[i].type;
    return -1;
}
