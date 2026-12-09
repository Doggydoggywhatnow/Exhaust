/* Writing links the way the settings ask, and finding a file from a link's text in memory: see include/exhaust_linkwrite.h and docs/formats.md
 * (*Links the way you ask (W8)*, *Links resolve*). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "exhaust_linkwrite.h"
#include "exhaust_nfc.h"
#include "store_internal.h"

ExLinkFormat ex_linkfmt_parse(const char *s) {
    if (s && !strcmp(s, "relative")) return EX_LINKFMT_RELATIVE;
    if (s && !strcmp(s, "absolute")) return EX_LINKFMT_ABSOLUTE;
    return EX_LINKFMT_SHORTEST;
}

static char *dupn(const char *s, size_t n) { char *p = malloc(n + 1); if (p) { memcpy(p, s, n); p[n] = 0; } return p; }
static int is_note(const char *p) { size_t n = strlen(p); return n > 3 && !strcmp(p + n - 3, ".md"); }
static const char *base_of(const char *p) { const char *s = strrchr(p, '/'); return s ? s + 1 : p; }
static size_t dir_len(const char *p) { const char *s = strrchr(p, '/'); return s ? (size_t)(s - p) + 1 : 0; }
static int depth_of(const char *p) { int d = 0; for (; *p; p++) if (*p == '/') d++; return d; }

char *ex_link_url_encode(const char *s, int encode_non_ascii) {
    size_t n = strlen(s), i, o = 0;
    char *out = malloc(n * 3 + 1);
    if (!out) return NULL;
    for (i = 0; i < n; i++) {
        unsigned char c = (unsigned char)s[i];
        if (c == ' ' || c == '%' || c == '(' || c == ')' || c == '<' || c == '>' || c == '#' || c == '?' || c < 0x20 || (c >= 0x80 && encode_non_ascii)) o += (size_t)sprintf(out + o, "%%%02X", c);
        else out[o++] = (char)c;
    }
    out[o] = 0;
    return out;
}

/* ---- finding a file from a link's text ---- */

/* The name key of a file as a link by name sees it: a note without `.md`, any other file with its extension. */
static char *file_name_key(const char *path) {
    const char *b = base_of(path);
    size_t n = strlen(b);
    if (is_note(path)) n -= 3;
    return ex_name_key(b, n);
}
/* The name key of the whole path, a note without `.md` (the names of kind 1). */
static char *file_path_key(const char *path) {
    size_t n = strlen(path);
    if (is_note(path)) n -= 3;
    return ex_name_key(path, n);
}

/* Which of two files a link in `from` finds first: the one in the folder of `from`, then the shallower, then the one that sorts first. */
static int better(const char *from, const char *a, const char *b) {
    size_t fd = from ? dir_len(from) : 0;
    int ain = from && dir_len(a) == fd && !strncmp(a, from, fd), bin = from && dir_len(b) == fd && !strncmp(b, from, fd);
    if (ain != bin) return ain;
    if (depth_of(a) != depth_of(b)) return depth_of(a) < depth_of(b);
    return strcmp(a, b) < 0;
}

/* Does the key of a path equal tkey, or end with "/" + tkey? */
static int key_ends_with(const char *k, const char *tkey) {
    size_t kl = strlen(k), tl = strlen(tkey);
    if (kl == tl) return !strcmp(k, tkey);
    return kl > tl && k[kl - tl - 1] == '/' && !strcmp(k + kl - tl, tkey);
}

/* By name (no `/` in the target) or by the end of a path. Returns the index of the best file, or -1. tkey is the target's key without `.md`. */
static long wiki_find(const ExLinkFiles *f, const char *from, const char *tkey, int by_path, size_t *count) {
    size_t i, c = 0;
    long best = -1;
    for (i = 0; i < f->n; i++) {
        char *k = by_path ? file_path_key(f->paths[i]) : file_name_key(f->paths[i]);
        int m = k && (by_path ? key_ends_with(k, tkey) : !strcmp(k, tkey));
        free(k);
        if (!m) continue;
        c++;
        if (best < 0 || better(from, f->paths[i], f->paths[best])) best = (long)i;
    }
    if (count) *count = c;
    return best;
}

static long exact_path(const ExLinkFiles *f, const char *path) {
    size_t i, n = strlen(path);
    for (i = 0; i < f->n; i++) {
        const char *p = f->paths[i];
        if (!strcmp(p, path) || (is_note(p) && strlen(p) == n + 3 && !strncmp(p, path, n))) return (long)i;
    }
    return -1;
}

int ex_linkfmt_resolve(const ExLinkFiles *f, const char *from, const char *target, int md, char *out, size_t cap) {
    long hit = -1;
    char *tkey;
    if (!f || !target || !target[0]) return 0;
    if (!from) from = "";
    if (md) {
        char *p = ex_path_normalize(from, dir_len(from), target);
        if (p) { hit = exact_path(f, p); free(p); }
        if (hit < 0) { p = ex_path_normalize("", 0, target); if (p) { hit = exact_path(f, p); free(p); } }
    }
    if (hit < 0 && !md && (!strncmp(target, "./", 2) || !strncmp(target, "../", 3))) {
        /* A hand-written [[../Note]] or [[./Note]]: from the note's folder, the whole path, case-insensitively (ISSUES 119c). */
        char *p = ex_path_normalize(from, dir_len(from), target);
        size_t i;
        tkey = p ? ex_link_target_key(p) : NULL;
        free(p);
        if (!tkey) return 0;
        for (i = 0; i < f->n && hit < 0; i++) {
            char *k = file_path_key(f->paths[i]);
            if (k && !strcmp(k, tkey)) hit = (long)i;
            free(k);
        }
        free(tkey);
        if (hit < 0) return 0;
    }
    if (hit < 0) {
        tkey = ex_link_target_key(target);
        if (!tkey) return 0;
        hit = wiki_find(f, from, tkey, strchr(target, '/') != NULL, NULL);
        free(tkey);
    }
    if (hit < 0) return 0;
    if (out && cap) snprintf(out, cap, "%s", f->paths[hit]);
    return 1;
}

/* ---- the text of a link ---- */

/* "a/b/c.md" seen from the folder "a/x/" is "../b/c.md". */
static char *relative_path(const char *from_dir, size_t dlen, const char *to) {
    size_t common = 0, i, ups = 0;
    char *out;
    for (i = 0; i < dlen; i++) if (from_dir[i] == '/') {
        size_t seg_end = i + 1;
        if (seg_end <= strlen(to) && !strncmp(from_dir, to, seg_end)) common = seg_end; else break;
    }
    for (i = common; i < dlen; i++) if (from_dir[i] == '/') ups++;
    out = malloc(ups * 3 + strlen(to) - common + 1);
    if (!out) return NULL;
    out[0] = 0;
    for (i = 0; i < ups; i++) strcat(out, "../");
    strcat(out, to + common);
    return out;
}

static char *without_md(const char *p) { size_t n = strlen(p); return dupn(p, n > 3 && !strcmp(p + n - 3, ".md") ? n - 3 : n); }

/* Does `text` (a wikilink target, or a Markdown destination) written in `from` find `to`? */
static int finds(const ExLinkFiles *f, const char *from, const char *text, int md, const char *to) {
    char out[1400];
    return ex_linkfmt_resolve(f, from, text, md, out, sizeof out) && !strcmp(out, to);
}

static char *with_ext(const char *wiki_text, int md, const char *to) {
    size_t n = strlen(wiki_text);
    char *out;
    if (!md || !is_note(to)) return dupn(wiki_text, n);
    out = malloc(n + 4);
    if (out) { memcpy(out, wiki_text, n); strcpy(out + n, ".md"); }
    return out;
}

char *ex_linkfmt_target(const ExLinkFiles *f, ExLinkFormat fmt, const char *from, const char *to, int md) {
    char *wiki_full = without_md(to), *cand = NULL, *res;
    if (!wiki_full) return NULL;
    if (!from) from = "";
    if (fmt == EX_LINKFMT_ABSOLUTE) cand = with_ext(wiki_full, md, to);
    else if (fmt == EX_LINKFMT_RELATIVE) {
        char *rel = relative_path(from, dir_len(from), to);
        if (rel && !md && !strncmp(rel, "../", 3)) { free(rel); rel = NULL; }                   /* a wikilink is found by name or by the end of a path, not placed: it never goes up */
        if (rel) {
            char *w = md ? dupn(rel, strlen(rel)) : without_md(rel);
            free(rel);
            cand = w;
        }
    } else {   /* shortest: the name, or the shortest end of the path that no other file ends with */
        size_t nseg = 1, k, i;
        for (i = 0; wiki_full[i]; i++) if (wiki_full[i] == '/') nseg++;
        for (k = 1; k <= nseg && !cand; k++) {
            const char *tail = wiki_full;
            size_t skip = nseg - k, count = 0;
            char *tk;
            while (skip && *tail) { if (*tail == '/') skip--; tail++; }
            tk = ex_link_target_key(tail);
            if (tk) { (void)wiki_find(f, from, tk, k > 1, &count); free(tk); }
            if (count <= 1) cand = with_ext(tail, md, to);
        }
    }
    if (cand && !finds(f, from, cand, md, to)) { free(cand); cand = NULL; }                      /* whatever is written must find the file */
    res = cand ? cand : with_ext(wiki_full, md, to);
    free(wiki_full);
    return res;
}

/* Escapes what would end the text of a Markdown link. */
static char *escape_text(const char *s) {
    size_t n = strlen(s), i, o = 0;
    char *out = malloc(n * 2 + 1);
    if (!out) return NULL;
    for (i = 0; i < n; i++) { if (s[i] == '[' || s[i] == ']' || s[i] == '\\') out[o++] = '\\'; out[o++] = s[i]; }
    out[o] = 0;
    return out;
}

char *ex_linkfmt_link(const ExLinkFiles *f, ExLinkFormat fmt, int wikilinks, const char *from, const char *to, const char *sub, const char *alias, int embed) {
    char *t = ex_linkfmt_target(f, fmt, from, to, !wikilinks), *out;
    size_t cap;
    if (!t) return NULL;
    if (!sub) sub = "";
    if (alias && !*alias) alias = NULL;
    if (wikilinks) {
        cap = strlen(t) + strlen(sub) + (alias ? strlen(alias) : 0) + 8;
        out = malloc(cap);
        if (out) snprintf(out, cap, "%s[[%s%s%s%s]]", embed ? "!" : "", t, sub, alias ? "|" : "", alias ? alias : "");
    } else {
        char *dest = ex_link_url_encode(t, 0), *subenc = sub[0] == '#' && sub[1] ? ex_link_url_encode(sub + 1, 0) : NULL, *name, *text, *esc;
        const char *b = base_of(to);
        size_t bn = strlen(b);
        if (is_note(to)) bn -= 3;
        name = dupn(b, bn);
        if (!dest || !name) { free(t); free(dest); free(subenc); free(name); return NULL; }
        {   /* the text: the alias, or the name (with the heading after it); an embed has none unless an alias is given */
            size_t tl = (alias ? strlen(alias) : 0) + bn + strlen(sub) + 8;                    /* room for the alias, or for the name, ` > ` and the heading */
            text = malloc(tl);
            if (text) {
                if (alias) snprintf(text, tl, "%s", alias);
                else if (embed) text[0] = 0;
                else if (sub[0] == '#' && sub[1]) snprintf(text, tl, "%s > %s", name, sub + 1);
                else snprintf(text, tl, "%s", name);
            }
        }
        esc = text ? escape_text(text) : NULL;
        cap = strlen(dest) + (subenc ? strlen(subenc) + 1 : 0) + (esc ? strlen(esc) : 0) + 8;
        out = esc ? malloc(cap) : NULL;
        if (out) snprintf(out, cap, "%s[%s](%s%s%s)", embed ? "!" : "", esc, dest, subenc ? "#" : "", subenc ? subenc : "");
        free(dest); free(subenc); free(name); free(text); free(esc);
    }
    free(t);
    return out;
}

/* ---- the paths of the index ---- */

int ex_linkfiles_load(ExIndex *r, ExLinkFiles *out) {
    sqlite3_stmt *st = ex_db_prepare(r, "SELECT path FROM files ORDER BY path");
    char **v = NULL;
    size_t n = 0, cap = 0;
    out->paths = NULL; out->n = 0;
    if (!st) return -1;
    while (sqlite3_step(st) == SQLITE_ROW) {
        const char *p = (const char *)sqlite3_column_text(st, 0);
        if (!p) continue;
        if (n == cap) { size_t nc = cap ? cap * 2 : 256; char **nv = realloc(v, nc * sizeof *nv); if (!nv) break; v = nv; cap = nc; }
        v[n] = dupn(p, strlen(p));
        if (v[n]) n++;
    }
    sqlite3_finalize(st);
    out->paths = (const char *const *)v; out->n = n;
    return 0;
}

void ex_linkfiles_free(ExLinkFiles *f) {
    size_t i;
    if (!f || !f->paths) return;
    for (i = 0; i < f->n; i++) free((char *)f->paths[i]);
    free((void *)f->paths);
    f->paths = NULL; f->n = 0;
}
