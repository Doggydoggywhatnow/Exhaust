/* link_format (W8): the text of a link the way use_wikilinks and link_format ask (include/exhaust_linkwrite.h, docs/formats.md *Links the way you ask (W8)*), and the
 * in-memory rules that find a file from a link's text.
 *   - the forms: a wikilink, an embed, an alias and a heading; a Markdown link with its text and its percent-encoded destination; shortest (the name, the shortest end of the
 *     path no other file ends with, the path), absolute and relative (a wikilink never goes up; a Markdown link does), and the check that falls back to the path;
 *   - the in-memory resolver and the index's resolver (ex_link_resolve) find the same file for what is written, for every file, every format, both kinds of link and several
 *     holders, on a vault with the same name in two folders, the same end of a path twice, a picture twice, a name with a blank and one that is not ASCII;
 *   - `ex_index_attached_only`: the attachments only a note uses (shared files, files a canvas names, notes and a note's own links excluded). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "exhaust_index.h"
#include "exhaust_linkwrite.h"
#include "exhaust_links.h"
#include "exhaust_platform.h"

static int failures;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)
#define ROOT "linkfmt_test_vault"

static const char *const FILES[] = {
    "Home.md", "Notes/Alpha.md", "Notes/Beta.md", "Notes/Sub/Gamma.md", "Other/Alpha.md", "Other/Sub/Gamma.md", "Other/Delta.md", "Pool/Here.md", "Pool/Sub/Gamma.md",
    "img/pic.png", "Archive/pic.png", "Docs/paper.pdf", "Docs/My Note.md", "\xC3\x9Cn\xC3\xAF" "code.md", "Tests.md", "Gallery.md", "Elsewhere.md", "Board.canvas", "snap.png", "shared.png", "held.png"
};
#define NFILES (sizeof FILES / sizeof FILES[0])

static void put(const char *rel, const char *text) {
    char path[700], dir[700], *slash;
    snprintf(path, sizeof path, "%s/%s", ROOT, rel);
    snprintf(dir, sizeof dir, "%s", path);
    slash = strrchr(dir, '/');
    if (slash) { *slash = 0; ex_platform_make_dirs(dir); }
    ex_platform_write_file_atomic(path, text, strlen(text));
}

static int streq(char *got, const char *want) {
    int ok = got && !strcmp(got, want);
    if (!ok) fprintf(stderr, "  got [%s], wanted [%s]\n", got ? got : "(null)", want);
    free(got);
    return ok;
}

int main(void) {
    ExLinkFiles files;
    ExIndex *w;
    char err[200], *root;
    size_t i;
    char *enc;
    int fmt, wiki;

    ex_platform_remove_tree(ROOT);
    ex_platform_remove_tree("linkfmt_test_db");
    for (i = 0; i < NFILES; i++) put(FILES[i], "x\n");
    put("Gallery.md", "# Gallery\n\n![[snap.png]]\n![[shared.png]]\n![[held.png]]\n[[Beta]] and ![[Notes/Beta]]\n");
    put("Elsewhere.md", "![[shared.png]]\n");
    put("Trip/Day 1.md", "![[trip1.png]]\n");                                   /* ISSUES 119 e: a folder's notes */
    put("Trip/Day 2.md", "![[trip1.png]] ![[trip2.png]] ![[local.png]]\n");
    put("Trip/local.png", "x\n");                                                /* inside the folder: it goes with the folder, not listed */
    put("trip1.png", "x\n"); put("trip2.png", "x\n");
    put("Postcard.md", "![[trip2.png]]\n");                                     /* a note outside also uses trip2 */
    put("Board.canvas", "{\"nodes\":[{\"id\":\"a\",\"type\":\"file\",\"file\":\"held.png\",\"x\":0,\"y\":0,\"width\":10,\"height\":10}],\"edges\":[]}");
    files.paths = FILES; files.n = NFILES;

    /* ---- the forms ---- */
    CHECK(streq(ex_linkfmt_link(&files, EX_LINKFMT_SHORTEST, 1, "Home.md", "Notes/Beta.md", "", NULL, 0), "[[Beta]]"));                       /* unique name: the name */
    CHECK(streq(ex_linkfmt_link(&files, EX_LINKFMT_SHORTEST, 1, "Home.md", "Notes/Alpha.md", "", NULL, 0), "[[Notes/Alpha]]"));              /* the same name twice: the path */
    CHECK(streq(ex_linkfmt_link(&files, EX_LINKFMT_SHORTEST, 1, "Home.md", "Other/Alpha.md", "", NULL, 0), "[[Other/Alpha]]"));
    CHECK(streq(ex_linkfmt_link(&files, EX_LINKFMT_SHORTEST, 1, "Home.md", "Notes/Sub/Gamma.md", "", NULL, 0), "[[Notes/Sub/Gamma]]"));    /* the end `Sub/Gamma` is twice too */
    CHECK(streq(ex_linkfmt_link(&files, EX_LINKFMT_SHORTEST, 1, "Home.md", "Other/Delta.md", "", NULL, 0), "[[Delta]]"));
    CHECK(streq(ex_linkfmt_link(&files, EX_LINKFMT_SHORTEST, 1, "Home.md", "img/pic.png", "", NULL, 1), "![[img/pic.png]]"));                  /* a picture twice: the path, as an embed */
    CHECK(streq(ex_linkfmt_link(&files, EX_LINKFMT_SHORTEST, 1, "Home.md", "Docs/paper.pdf", "", NULL, 1), "![[paper.pdf]]"));
    CHECK(streq(ex_linkfmt_link(&files, EX_LINKFMT_SHORTEST, 1, "Home.md", "Docs/paper.pdf", "", NULL, 0), "[[paper.pdf]]"));
    CHECK(streq(ex_linkfmt_link(&files, EX_LINKFMT_SHORTEST, 1, "Home.md", "Docs/My Note.md", "", NULL, 0), "[[My Note]]"));
    CHECK(streq(ex_linkfmt_link(&files, EX_LINKFMT_SHORTEST, 1, "Home.md", "\xC3\x9Cn\xC3\xAF" "code.md", "", NULL, 0), "[[\xC3\x9Cn\xC3\xAF" "code]]"));
    CHECK(streq(ex_linkfmt_link(&files, EX_LINKFMT_SHORTEST, 1, "Home.md", "Notes/Beta.md", "#Intro", "shown", 0), "[[Beta#Intro|shown]]"));
    CHECK(streq(ex_linkfmt_link(&files, EX_LINKFMT_SHORTEST, 1, "Home.md", "Notes/Beta.md", "#^abc", NULL, 0), "[[Beta#^abc]]"));
    CHECK(streq(ex_linkfmt_link(&files, EX_LINKFMT_ABSOLUTE, 1, "Notes/Alpha.md", "Notes/Beta.md", "", NULL, 0), "[[Notes/Beta]]"));
    CHECK(streq(ex_linkfmt_link(&files, EX_LINKFMT_ABSOLUTE, 1, "Home.md", "Docs/paper.pdf", "", NULL, 1), "![[Docs/paper.pdf]]"));
    CHECK(streq(ex_linkfmt_link(&files, EX_LINKFMT_RELATIVE, 1, "Notes/Alpha.md", "Notes/Beta.md", "", NULL, 0), "[[Beta]]"));              /* the same folder */
    CHECK(streq(ex_linkfmt_link(&files, EX_LINKFMT_RELATIVE, 1, "Notes/Alpha.md", "Notes/Sub/Gamma.md", "", NULL, 0), "[[Sub/Gamma]]"));      /* below it (and it finds this one: the folder sorts first) */
    CHECK(streq(ex_linkfmt_link(&files, EX_LINKFMT_RELATIVE, 1, "Notes/Alpha.md", "Other/Delta.md", "", NULL, 0), "[[Other/Delta]]"));        /* a wikilink never goes up: the path from the vault */
    CHECK(streq(ex_linkfmt_link(&files, EX_LINKFMT_RELATIVE, 1, "Pool/Here.md", "Pool/Sub/Gamma.md", "", NULL, 0), "[[Pool/Sub/Gamma]]"));  /* `Sub/Gamma` would find Notes/Sub/Gamma: checked, so the path */
    /* Markdown links */
    CHECK(streq(ex_linkfmt_link(&files, EX_LINKFMT_SHORTEST, 0, "Home.md", "Notes/Beta.md", "", NULL, 0), "[Beta](Beta.md)"));
    CHECK(streq(ex_linkfmt_link(&files, EX_LINKFMT_SHORTEST, 0, "Home.md", "Notes/Alpha.md", "", NULL, 0), "[Alpha](Notes/Alpha.md)"));
    CHECK(streq(ex_linkfmt_link(&files, EX_LINKFMT_SHORTEST, 0, "Home.md", "Docs/My Note.md", "", NULL, 0), "[My Note](My%20Note.md)"));
    CHECK(streq(ex_linkfmt_link(&files, EX_LINKFMT_SHORTEST, 0, "Home.md", "Notes/Beta.md", "", "shown", 0), "[shown](Beta.md)"));
    CHECK(streq(ex_linkfmt_link(&files, EX_LINKFMT_SHORTEST, 0, "Home.md", "Notes/Beta.md", "#Big idea", NULL, 0), "[Beta > Big idea](Beta.md#Big%20idea)"));
    CHECK(streq(ex_linkfmt_link(&files, EX_LINKFMT_SHORTEST, 0, "Home.md", "Docs/paper.pdf", "", NULL, 1), "![](paper.pdf)"));
    CHECK(streq(ex_linkfmt_link(&files, EX_LINKFMT_SHORTEST, 0, "Home.md", "Docs/paper.pdf", "", NULL, 0), "[paper.pdf](paper.pdf)"));
    CHECK(streq(ex_linkfmt_link(&files, EX_LINKFMT_SHORTEST, 0, "Home.md", "img/pic.png", "", NULL, 1), "![](img/pic.png)"));
    CHECK(streq(ex_linkfmt_link(&files, EX_LINKFMT_ABSOLUTE, 0, "Notes/Alpha.md", "Other/Delta.md", "", NULL, 0), "[Delta](Other/Delta.md)"));
    CHECK(streq(ex_linkfmt_link(&files, EX_LINKFMT_RELATIVE, 0, "Notes/Alpha.md", "Other/Delta.md", "", NULL, 0), "[Delta](../Other/Delta.md)"));   /* a Markdown link may go up */
    CHECK(streq(ex_linkfmt_link(&files, EX_LINKFMT_RELATIVE, 0, "Notes/Alpha.md", "Notes/Sub/Gamma.md", "", NULL, 0), "[Gamma](Sub/Gamma.md)"));
    CHECK(streq(ex_linkfmt_link(&files, EX_LINKFMT_RELATIVE, 0, "Home.md", "Notes/Beta.md", "", NULL, 0), "[Beta](Notes/Beta.md)"));
    CHECK(streq(ex_linkfmt_link(&files, EX_LINKFMT_SHORTEST, 0, "Home.md", "Notes/Beta.md", "", "a [b] c", 0), "[a \\[b\\] c](Beta.md)"));           /* brackets in the text are escaped */
    enc = ex_link_url_encode("a b(c)%d#e?f<g>", 0);
    CHECK(enc && !strcmp(enc, "a%20b%28c%29%25d%23e%3Ff%3Cg%3E"));
    free(enc);
    enc = ex_link_url_encode("\xC3\xA9", 0); CHECK(enc && !strcmp(enc, "\xC3\xA9")); free(enc);
    enc = ex_link_url_encode("\xC3\xA9", 1); CHECK(enc && !strcmp(enc, "%C3%A9")); free(enc);
    CHECK(ex_linkfmt_parse("relative") == EX_LINKFMT_RELATIVE && ex_linkfmt_parse("absolute") == EX_LINKFMT_ABSOLUTE && ex_linkfmt_parse("shortest") == EX_LINKFMT_SHORTEST && ex_linkfmt_parse("nonsense") == EX_LINKFMT_SHORTEST && ex_linkfmt_parse(NULL) == EX_LINKFMT_SHORTEST);
    {   /* a file the list does not know (made a moment ago): the path from the vault, never an empty link */
        char *t = ex_linkfmt_target(&files, EX_LINKFMT_SHORTEST, "Home.md", "New/Just made.md", 0);
        CHECK(t && !strcmp(t, "New/Just made"));
        free(t);
    }

    /* ---- the in-memory rules against the index's ---- */
    root = ex_platform_realpath(ROOT);
    w = ex_index_open("linkfmt_test_db/index.db", 1, err, sizeof err);
    CHECK(w != NULL && root != NULL);
    if (w && root) {
        long checked = 0, bad = 0;
        static const char *const holders[] = { "Home.md", "Notes/Alpha.md", "Other/Alpha.md", "Pool/Here.md", "Docs/My Note.md" };
        size_t h;
        char out[1400];
        CHECK(ex_index_sync(w, root, NULL, 0, NULL, NULL, NULL) == 0);
        for (fmt = EX_LINKFMT_SHORTEST; fmt <= EX_LINKFMT_ABSOLUTE; fmt++)
            for (wiki = 0; wiki <= 1; wiki++)
                for (h = 0; h < sizeof holders / sizeof holders[0]; h++)
                    for (i = 0; i < NFILES; i++) {
                        char *t = ex_linkfmt_target(&files, (ExLinkFormat)fmt, holders[h], FILES[i], !wiki);
                        int mem, idx_ok;
                        int64_t id;
                        char *path;
                        if (!t) { bad++; continue; }
                        mem = ex_linkfmt_resolve(&files, holders[h], t, !wiki, out, sizeof out) && !strcmp(out, FILES[i]);
                        id = ex_link_resolve(w, holders[h], t, wiki ? EX_LINK_WIKI : EX_LINK_MD);
                        path = id ? ex_index_file_path(w, id) : NULL;
                        idx_ok = path && !strcmp(path, FILES[i]);
                        free(path);
                        checked++;
                        if (!mem || !idx_ok) { bad++; fprintf(stderr, "  format %d %s from %s to %s: wrote [%s]: memory %d, index %d\n", fmt, wiki ? "wikilink" : "markdown", holders[h], FILES[i], t, mem, idx_ok); }
                        free(t);
                    }
        CHECK(bad == 0 && checked == (long)(3 * 2 * 5 * NFILES));
        {   /* the two resolvers agree about links that were written by hand */
            static const struct { const char *from, *target; int md; } hand[] = {
                { "Notes/x.md", "Alpha", 0 }, { "Other/x.md", "Alpha", 0 }, { "Home.md", "Alpha", 0 }, { "Home.md", "alpha", 0 }, { "Home.md", "Sub/Gamma", 0 }, { "Pool/Here.md", "Sub/Gamma", 0 },
                { "Home.md", "Notes/Sub/Gamma", 0 }, { "Home.md", "pic.png", 0 }, { "Home.md", "img/pic.png", 0 }, { "Home.md", "Beta.md", 0 }, { "Home.md", "Nothing", 0 },
                { "Notes/Alpha.md", "../Other/Delta.md", 1 }, { "Notes/Alpha.md", "Beta.md", 1 }, { "Home.md", "Notes/Beta.md", 1 }, { "Home.md", "Delta.md", 1 }, { "Home.md", "Beta", 1 }, { "Home.md", "../Beta.md", 1 },
                { "Notes/Alpha.md", "../Other/Delta", 0 }, { "Notes/Sub/Gamma.md", "../beta", 0 }, { "Notes/Alpha.md", "./Sub/Gamma", 0 }, { "Notes/Alpha.md", "../../Home", 0 }, { "Notes/Alpha.md", "../Delta", 0 }
            };
            for (i = 0; i < sizeof hand / sizeof hand[0]; i++) {
                int mem = ex_linkfmt_resolve(&files, hand[i].from, hand[i].target, hand[i].md, out, sizeof out);
                int64_t id = ex_link_resolve(w, hand[i].from, hand[i].target, hand[i].md ? EX_LINK_MD : EX_LINK_WIKI);
                char *path = id ? ex_index_file_path(w, id) : NULL;
                if (mem != (path != NULL) || (mem && strcmp(out, path))) { fprintf(stderr, "  %s -> %s (%s): memory [%s], index [%s]\n", hand[i].from, hand[i].target, hand[i].md ? "md" : "wiki", mem ? out : "none", path ? path : "none"); failures++; }
                free(path);
            }
            /* ISSUES 119c: a hand-written [[../Note]] is read from the note's folder */
            {
                static const struct { const char *from, *target, *want; } rel[] = {
                    { "Notes/Alpha.md", "../Other/Delta", "Other/Delta.md" }, { "Notes/Sub/Gamma.md", "../beta", "Notes/Beta.md" },
                    { "Notes/Alpha.md", "./Sub/Gamma", "Notes/Sub/Gamma.md" }, { "Notes/Alpha.md", "../Delta", NULL }, { "Notes/Alpha.md", "../../Home", NULL }
                };
                for (i = 0; i < sizeof rel / sizeof rel[0]; i++) {
                    int mem = ex_linkfmt_resolve(&files, rel[i].from, rel[i].target, 0, out, sizeof out);
                    int64_t id = ex_link_resolve(w, rel[i].from, rel[i].target, EX_LINK_WIKI);
                    char *path = id ? ex_index_file_path(w, id) : NULL;
                    if (rel[i].want && !(mem && !strcmp(out, rel[i].want))) fprintf(stderr, "  rel %s -> %s: [%s]\n", rel[i].from, rel[i].target, mem ? out : "none");
                    if (rel[i].want) { CHECK(mem && !strcmp(out, rel[i].want)); CHECK(path && !strcmp(path, rel[i].want)); }
                    else { CHECK(!mem); CHECK(!path); }
                    free(path);
                }
                /* two folders deep, "../" used to leave "a//b" (both resolvers, Markdown links too) */
                CHECK(ex_linkfmt_resolve(&files, "Notes/Sub/Gamma.md", "../Beta.md", 1, out, sizeof out) && !strcmp(out, "Notes/Beta.md"));
                {
                    int64_t id = ex_link_resolve(w, "Notes/Sub/Gamma.md", "../Beta.md", EX_LINK_MD);
                    char *path = id ? ex_index_file_path(w, id) : NULL;
                    CHECK(path && !strcmp(path, "Notes/Beta.md"));
                    free(path);
                }
            }
        }

        /* ---- the attachments only a note uses ---- */
        {
            char **v = NULL;
            size_t n = 0, k;
            int snap = 0, shared = 0, held = 0, notes = 0;
            CHECK(ex_index_attached_only(w, root, "Gallery.md", &v, &n) == 0);
            for (k = 0; k < n; k++) {
                if (!strcmp(v[k], "snap.png")) snap = 1;
                else if (!strcmp(v[k], "shared.png")) shared = 1;
                else if (!strcmp(v[k], "held.png")) held = 1;
                else if (strstr(v[k], ".md")) notes = 1;
            }
            CHECK(snap && !shared && !held && !notes && n == 1);                        /* its own picture; not the one another note embeds, not the one a canvas names, no note */
            ex_attached_free(v, n);
            CHECK(ex_index_attached_only(w, root, "Elsewhere.md", &v, &n) == 0 && n == 0);   /* its only attachment is shared with Gallery */
            ex_attached_free(v, n);
            CHECK(ex_index_attached_only(w, root, "Nothing.md", &v, &n) == 0 && n == 0 && v == NULL);
            CHECK(ex_index_attached_only(w, root, "Trip", &v, &n) == 0 && n == 1 && v && !strcmp(v[0], "trip1.png"));   /* a folder: only what its notes alone use, outside it */
            ex_attached_free(v, n);
            CHECK(ex_index_attached_only(w, root, "Tri", &v, &n) == 0 && n == 0);         /* a prefix of a folder's name is not the folder */
            ex_attached_free(v, n);
        }
        ex_index_close(w);
    }
    free(root);
    ex_platform_remove_tree(ROOT);
    ex_platform_remove_tree("linkfmt_test_db");
    if (failures) { fprintf(stderr, "%d check(s) failed\n", failures); return 1; }
    printf("link_format: ok\n");
    return 0;
}
