/* The attachments only one note uses (W8, `delete_attachments`): see docs/formats.md, *Links the way you ask (W8)*. */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "exhaust_links.h"
#include "exhaust_platform.h"
#include "exhaust_vault.h"
#include "store_internal.h"

static char *dupn(const char *s, size_t n) { char *p = malloc(n + 1); if (p) { memcpy(p, s, n); p[n] = 0; } return p; }

/* A case-blind search that does not need the text to end in a NUL (a canvas file is read whole). */
static int contains_ci(const char *hay, size_t hn, const char *needle) {
    size_t nn = strlen(needle), i, k;
    if (!nn || nn > hn) return 0;
    for (i = 0; i + nn <= hn; i++) {
        for (k = 0; k < nn; k++) if (tolower((unsigned char)hay[i + k]) != tolower((unsigned char)needle[k])) break;
        if (k == nn) return 1;
    }
    return 0;
}

void ex_attached_free(char **v, size_t n) { size_t i; for (i = 0; i < n; i++) free(v[i]); free(v); }

/* Is `p` the folder `dir` or inside it (dir without a slash at its end)? */
static int under(const char *p, const char *dir, size_t dl) { return !strncmp(p, dir, dl) && p[dl] == '/'; }

int ex_index_attached_only(ExIndex *r, const char *vault_root, const char *path, char ***out, size_t *n) {
    ExLinkItem *items = NULL;
    size_t ni = 0, i, k, cnt = 0, cap = 0, dl = strlen(path), ns = 0, si;
    char **v = NULL, **srcs = NULL;
    sqlite3_stmt *st;
    int folder = 0;
    *out = NULL; *n = 0;
    /* a folder (ISSUES 119 e): the notes inside it, and the files only they use that are not inside it themselves (those go with the folder) */
    st = ex_db_prepare(r, "SELECT 1 FROM files WHERE path = ?1");
    if (!st) return -1;
    sqlite3_bind_text(st, 1, path, -1, SQLITE_TRANSIENT);
    folder = sqlite3_step(st) != SQLITE_ROW;
    sqlite3_finalize(st);
    if (folder) {
        size_t sc = 0;
        char *pre = malloc(dl + 2);
        if (!pre) return -1;
        memcpy(pre, path, dl); pre[dl] = '/'; pre[dl + 1] = 0;
        st = ex_db_prepare(r, "SELECT path FROM files WHERE substr(path, 1, ?2) = ?1");
        if (!st) { free(pre); return -1; }
        sqlite3_bind_text(st, 1, pre, -1, SQLITE_TRANSIENT);
        sqlite3_bind_int(st, 2, (int)(dl + 1));
        while (sqlite3_step(st) == SQLITE_ROW) {
            const char *q = (const char *)sqlite3_column_text(st, 0);
            if (!q || ex_file_kind(q) != EX_KIND_MARKDOWN) continue;
            if (ns == sc) { size_t nc = sc ? sc * 2 : 16; char **nv = realloc(srcs, nc * sizeof *nv); if (!nv) break; srcs = nv; sc = nc; }
            srcs[ns] = dupn(q, strlen(q));
            if (srcs[ns]) ns++;
        }
        sqlite3_finalize(st);
        free(pre);
        if (!ns) { free(srcs); return 0; }
    } else {
        srcs = malloc(sizeof *srcs);
        if (!srcs || !(srcs[0] = dupn(path, dl))) { free(srcs); return -1; }
        ns = 1;
    }
    for (si = 0; si < ns; si++) {
        const char *src = srcs[si];
        if (ex_links_outgoing(r, src, &items, &ni) != 0) continue;
        for (i = 0; i < ni; i++) {                                                    /* what the note links or embeds, once each, that is not a note, a base or a canvas */
            const char *d = items[i].dest;
            ExFileKind kind;
            ExLinkItem *bl = NULL;
            size_t nb = 0, b;
            int dup = 0, mine = 1;
            if (!d || !strcmp(d, src) || (folder && under(d, path, dl))) continue;
            kind = ex_file_kind(d);
            if (kind == EX_KIND_MARKDOWN || kind == EX_KIND_BASE || kind == EX_KIND_CANVAS) continue;
            for (k = 0; k < cnt; k++) if (!strcmp(v[k], d)) { dup = 1; break; }
            if (dup) continue;
            if (ex_links_backlinks(r, d, &bl, &nb) != 0) continue;                     /* no file outside may link it */
            for (b = 0; b < nb; b++) if (folder ? !under(bl[b].source, path, dl) : strcmp(bl[b].source, path) != 0) { mine = 0; break; }
            ex_link_items_free(bl, nb);
            if (!mine) continue;
            if (cnt == cap) { size_t nc = cap ? cap * 2 : 16; char **nv = realloc(v, nc * sizeof *nv); if (!nv) continue; v = nv; cap = nc; }
            v[cnt] = dupn(d, strlen(d));
            if (v[cnt]) cnt++;
        }
        ex_link_items_free(items, ni);
        items = NULL; ni = 0;
    }
    for (si = 0; si < ns; si++) free(srcs[si]);
    free(srcs);
    /* a canvas or a base that mentions the file's name keeps it: Exhaust does not parse them for this */
    st = cnt ? ex_db_prepare(r, "SELECT path FROM files WHERE path LIKE '%.canvas' OR path LIKE '%.base'") : NULL;
    if (st) {
        while (sqlite3_step(st) == SQLITE_ROW && cnt) {
            const char *p = (const char *)sqlite3_column_text(st, 0);
            char *abs, *text;
            size_t len = 0;
            if (!p) continue;
            abs = malloc(strlen(vault_root) + strlen(p) + 2);
            if (!abs) continue;
            sprintf(abs, "%s/%s", vault_root, p);
            text = ex_platform_read_file(abs, &len);
            free(abs);
            if (!text) continue;
            for (k = 0; k < cnt;) {
                const char *b = strrchr(v[k], '/');
                if (contains_ci(text, len, b ? b + 1 : v[k])) { free(v[k]); v[k] = v[--cnt]; } else k++;
            }
            free(text);
        }
        sqlite3_finalize(st);
    }
    if (!cnt) { free(v); v = NULL; }
    *out = v; *n = cnt;
    return 0;
}
