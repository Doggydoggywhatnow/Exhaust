/* reading_props (W6): the properties of a note in reading mode, by the setting properties_in_document. visible: the page's first block is a two-column table of the
 * first level keys (the one live preview draws; a list's items joined by commas) and the note's text follows; hidden: nothing of the YAML is on the page (what the other
 * builders do, and what every page did before); source: the YAML as a code block. A note with no front matter, or with no properties, gets nothing in any mode; a front
 * matter that is not closed is not one. The page built without the setting shows none (the export, an embedded note, the slides). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "exhaust_reading.h"

static int failures;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

static char *plain(const char *text, int props) {
    ExReading *r = ex_reading_build_props(text, strlen(text), 0, props);
    char *p = r ? ex_reading_plain_text(r) : NULL;
    ex_reading_free(r);
    return p;
}

static size_t tables(const char *text, int props) {
    ExReading *r = ex_reading_build_props(text, strlen(text), 0, props);
    size_t i, n = 0;
    for (i = 0; r && i < ex_reading_block_count(r); i++) if (ex_reading_block(r, i)->ncells > 0) n++;
    ex_reading_free(r);
    return n;
}

int main(void) {
    const char *note = "---\ntitle: My note\ntags:\n  - alpha\n  - beta\ndone: true\ncount: 3\n---\nThe body text.\n";
    char *v, *h, *s;

    v = plain(note, 0); h = plain(note, 1); s = plain(note, 2);
    CHECK(v && h && s);
    if (v && h && s) {
        CHECK(strstr(v, "title") && strstr(v, "My note") && strstr(v, "alpha, beta") && strstr(v, "count"));      /* visible: the table, with the list joined */
        CHECK(strstr(v, "The body text.") != NULL);
        CHECK(strstr(v, "title") < strstr(v, "The body text."));                                                    /* ... first */
        CHECK(!strstr(h, "title") && !strstr(h, "alpha") && strstr(h, "The body text."));                           /* hidden: none of it */
        CHECK(strstr(s, "title: My note") && strstr(s, "  - alpha") && strstr(s, "The body text."));                /* source: the lines as written */
    }
    CHECK(tables(note, 0) >= 1 && tables(note, 1) == 0);
    free(v); free(h); free(s);

    {   /* ISSUES 107 c: a links value is a link in the table (a click follows it), not its name as plain text; a flow list still loses its brackets */
        const char *ln = "---\nrelated: \"[[Beta]]\"\nnamed: \"[[Beta|the beta]]\"\nlist: [a, b]\n---\nBody.\n";
        ExReading *r = ex_reading_build_props(ln, strlen(ln), 0, 0);
        size_t bi, c, q;
        int links = 0;
        char *p = r ? ex_reading_plain_text(r) : NULL;
        CHECK(p && strstr(p, "Beta") && strstr(p, "the beta") && strstr(p, "a, b") && !strstr(p, "[[") && !strstr(p, "[a"));
        for (bi = 0; r && bi < ex_reading_block_count(r); bi++) {
            const ExRBlock *b = ex_reading_block(r, bi);
            for (c = 0; c < b->ncells; c++) for (q = 0; q < b->cells[c].n; q++) {
                const ExRSpan *sp = &b->cells[c].spans[q];
                if (sp->kind == EX_RSK_LINK_INTERNAL && sp->target && !strncmp(sp->target, "Beta", 4)) links++;
            }
        }
        CHECK(links >= 2);
        free(p); ex_reading_free(r);
    }

    {   /* the builders that were not told keep the page as it was */
        ExReading *r = ex_reading_build_ex(note, strlen(note), 0);
        char *p = r ? ex_reading_plain_text(r) : NULL;
        CHECK(p && !strstr(p, "title") && strstr(p, "The body text."));
        free(p); ex_reading_free(r);
        r = ex_reading_build(note, strlen(note));
        p = r ? ex_reading_plain_text(r) : NULL;
        CHECK(p && !strstr(p, "alpha"));
        free(p); ex_reading_free(r);
    }

    {   /* nothing to show: no front matter, an empty one, one with no key, one that is never closed */
        const char *none[] = { "Just text.\n", "---\n---\nBody.\n", "---\n# a comment only\n---\nBody.\n", "---\ntitle: never closed\nBody.\n" };
        size_t i;
        for (i = 0; i < sizeof none / sizeof *none; i++) {
            CHECK(tables(none[i], 0) == 0);
            v = plain(none[i], 0); s = plain(none[i], 2);
            CHECK(v && strstr(v, "Body.") != NULL ? 1 : strstr(none[i], "Body.") == NULL);
            free(v); free(s);
        }
        s = plain("---\ntitle: never closed\nBody.\n", 2);
        CHECK(s && strstr(s, "title: never closed") != NULL);                  /* (not a front matter, so it is the page's own text in every mode) */
        free(s);
    }

    {   /* a value with a bar, quotes and a flow list: the table cell is safe and readable */
        const char *n2 = "---\nlinks: [\"a|b\", c]\nnote: \"quoted\"\n---\nx\n";
        v = plain(n2, 0);
        CHECK(v && strstr(v, "links") && strstr(v, "a|b, c") && strstr(v, "quoted") && !strstr(v, "\"quoted\""));
        free(v);
    }

    if (failures) { fprintf(stderr, "%d check(s) failed\n", failures); return 1; }
    printf("ok\n");
    return 0;
}
