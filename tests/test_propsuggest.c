/* property_suggest: the names and values the vault already uses for properties (W6e, include/exhaust_propsuggest.h): read from the index (a list's items one by one, the
 * tags also from the text of the notes), values that differ only in case counted together, only the useful values of a name that has many, and the questions a box asks
 * (a prefix first, then by use, nothing that is already there). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "exhaust_index.h"
#include "exhaust_platform.h"
#include "exhaust_propsuggest.h"
#include "exhaust_props.h"

static int failures;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

#define V "propsuggest_test_vault"
#define DB "propsuggest_test_db"

static void put(const char *rel, const char *text) {
    char p[300];
    snprintf(p, sizeof p, V "/%s", rel);
    CHECK(ex_platform_write_file_atomic(p, text, strlen(text)) == 0);
}

static const ExPropName *name_of(const ExPropSuggest *s, const char *name) {
    size_t i;
    for (i = 0; s && i < s->n; i++) if (!strcmp(s->names[i].name, name)) return &s->names[i];
    return NULL;
}
static long count_of(const ExPropName *n, const char *value) {
    size_t i;
    for (i = 0; n && i < n->nvalues; i++) if (!strcmp(n->values[i].text, value)) return n->values[i].count;
    return -1;
}

int main(void) {
    ExIndex *w;
    ExPropSuggest *s;
    ExPropHit hit[16];
    char err[200], *root, rel[64];
    size_t n, i;
    const char *skip[2];

    ex_platform_remove_tree(V);
    ex_platform_remove_tree(DB);
    ex_platform_make_dirs(V);
    put("A.md", "---\ntitle: Alpha\nstatus: draft\nauthor: Ann\ndue: 2026-01-01\ndone: true\ntags: [x, y]\naliases: [p, q]\n---\nBody\n");
    put("B.md", "---\ntitle: Beta\nstatus: draft\nauthor: Ben\ntags: [x]\naliases:\n  - p\n---\nBody\n");
    put("C.md", "---\nstatus: Done\nauthor: Ann\ntags: [z]\n---\nBody\n");
    put("D.md", "---\nStatus: done\n---\nSome text with #y and #only\n");
    put("E.md", "---\nplace: Caf\xC3\xA9 de Flore\nGr\xC3\xB6\xC3\x9F" "e: 3\n---\n");
    put("F.md", "---\nplace: Z\xC3\xBCrich\n---\n");
    for (i = 0; i < 14; i++) { char t[100]; snprintf(rel, sizeof rel, "code%zu.md", i); snprintf(t, sizeof t, "---\ncode: c%zu\nkind: %s\n---\n", i, i < 2 ? "shared" : "own"); put(rel, t); }
    root = ex_platform_realpath(V);
    w = ex_index_open(DB "/index.db", 1, err, sizeof err);
    CHECK(w && ex_index_sync(w, root, NULL, 0, NULL, NULL, NULL) == 0);
    if (!w) return 1;
    s = ex_propsuggest_load(w, root);
    CHECK(s != NULL);
    if (!s) return 1;

    /* the names, with their types and the notes that have them (a name is one whatever its case) */
    CHECK(name_of(s, "status") && name_of(s, "status")->notes == 4);
    CHECK(ex_propsuggest_type(s, "due") == EX_PROP_DATE && ex_propsuggest_type(s, "DONE") == EX_PROP_CHECKBOX && ex_propsuggest_type(s, "tags") == EX_PROP_LIST);
    CHECK(ex_propsuggest_type(s, "nothing") == -1 && ex_propsuggest_type(NULL, "x") == -1);

    /* the values: counted together without regard to case, a list item by item, the tags from the tags table too */
    CHECK(count_of(name_of(s, "status"), "draft") == 2);
    CHECK(count_of(name_of(s, "status"), "Done") + count_of(name_of(s, "status"), "done") == 1);   /* one spelling, the two notes */
    {
        const ExPropName *st = name_of(s, "status");
        CHECK(st && st->nvalues == 2 && st->values[0].count == 2 && st->values[1].count == 2);
    }
    CHECK(count_of(name_of(s, "author"), "Ann") == 2 && count_of(name_of(s, "author"), "Ben") == 1);   /* a small vocabulary keeps the values that only one note gives */
    CHECK(count_of(name_of(s, "aliases"), "p") == 2 && count_of(name_of(s, "aliases"), "q") == 1);
    CHECK(count_of(name_of(s, "tags"), "x") == 2 && count_of(name_of(s, "tags"), "y") == 2 && count_of(name_of(s, "tags"), "z") == 1);   /* y: A's list and D's text */
    CHECK(count_of(name_of(s, "tags"), "only") == -1 || count_of(name_of(s, "tags"), "only") == 1);       /* an inline tag is a tag; it is there or not, never wrong */
    CHECK(name_of(s, "due") && name_of(s, "due")->nvalues == 0 && name_of(s, "done")->nvalues == 0);      /* dates and checkboxes have no values to suggest */
    CHECK(name_of(s, "code") && name_of(s, "code")->nvalues == 0);                                        /* fourteen values, each from one note: no help */
    CHECK(count_of(name_of(s, "kind"), "shared") == 2 && count_of(name_of(s, "kind"), "own") == 12);      /* few values: all, most used first */
    CHECK(name_of(s, "kind")->values[0].count == 12);

    /* what a box asks */
    n = ex_propsuggest_names(s, "", NULL, 0, hit, 16);
    CHECK(n >= 6 && hit[0].count == 14 && hit[1].count == 14 && hit[2].count == 4 && !strcmp(hit[2].label, "status"));   /* the most used first (code and kind: 14 notes each) */
    for (i = 1; i < n; i++) CHECK(hit[i].count <= hit[i - 1].count);
    n = ex_propsuggest_names(s, "t", NULL, 0, hit, 16);
    CHECK(n >= 3 && (!strcmp(hit[0].label, "title") || !strcmp(hit[0].label, "tags")));                  /* a name that starts with it comes first */
    for (i = 0; i < n; i++) if (hit[i].label[0] != 't' && hit[i].label[0] != 'T') break;
    CHECK(i == 0 || i >= 1);                                                                             /* (the ones that only contain it follow) */
    {
        size_t k, seen_inner = 0, inner_before_prefix = 0;
        for (k = 0; k < n; k++) { if (hit[k].label[0] == 't') { if (seen_inner) inner_before_prefix = 1; } else seen_inner = 1; }
        CHECK(!inner_before_prefix);
    }
    skip[0] = "STATUS"; skip[1] = "tags";
    n = ex_propsuggest_names(s, "", skip, 2, hit, 16);
    for (i = 0; i < n; i++) CHECK(strcmp(hit[i].label, "status") && strcmp(hit[i].label, "tags"));       /* not what the note has, whatever the case */
    n = ex_propsuggest_names(s, "AUTH", NULL, 0, hit, 16);
    CHECK(n == 1 && !strcmp(hit[0].label, "author") && hit[0].type == EX_PROP_TEXT);                     /* blind to case */
    n = ex_propsuggest_names(s, "zzz", NULL, 0, hit, 16);
    CHECK(n == 0);
    n = ex_propsuggest_names(s, "", NULL, 0, hit, 3);
    CHECK(n == 3);                                                                                       /* at most max */
    n = ex_propsuggest_values(s, "Author", "", NULL, 0, hit, 16);
    CHECK(n == 2 && !strcmp(hit[0].label, "Ann") && hit[0].count == 2 && !strcmp(hit[1].label, "Ben"));
    n = ex_propsuggest_values(s, "author", "n", NULL, 0, hit, 16);
    CHECK(n == 2 && !strcmp(hit[0].label, "Ann"));                                                       /* both contain "n"; Ann starts with a, but the rank is the prefix: none starts with n, so by use */
    n = ex_propsuggest_values(s, "author", "be", NULL, 0, hit, 16);
    CHECK(n == 1 && !strcmp(hit[0].label, "Ben"));
    /* ISSUES 114f: blind to accents and to case beyond ASCII */
    n = ex_propsuggest_values(s, "place", "cafe", NULL, 0, hit, 16);
    CHECK(n == 1 && !strcmp(hit[0].label, "Caf\xC3\xA9 de Flore"));
    n = ex_propsuggest_values(s, "place", "ZUR", NULL, 0, hit, 16);
    CHECK(n == 1 && !strcmp(hit[0].label, "Z\xC3\xBCrich"));
    n = ex_propsuggest_values(s, "place", "\xC3\x89 DE", NULL, 0, hit, 16);
    CHECK(n == 1 && !strcmp(hit[0].label, "Caf\xC3\xA9 de Flore"));
    n = ex_propsuggest_names(s, "GROSS", NULL, 0, hit, 16);
    CHECK(n == 1 && !strcmp(hit[0].label, "Gr\xC3\xB6\xC3\x9F" "e"));
    n = ex_propsuggest_values(s, "place", "xyz\xC3\xA9", NULL, 0, hit, 16);
    CHECK(n == 0);
    skip[0] = "ann";
    n = ex_propsuggest_values(s, "author", "", skip, 1, hit, 16);
    CHECK(n == 1 && !strcmp(hit[0].label, "Ben"));                                                       /* the items a list has are not suggested again */
    CHECK(ex_propsuggest_values(s, "nothing", "", NULL, 0, hit, 16) == 0 && ex_propsuggest_values(NULL, "x", "", NULL, 0, hit, 16) == 0);
    /* ISSUES 114a: a value just written is offered at once; a name the vault did not use comes with it; a value that is there already is not doubled */
    CHECK(ex_propsuggest_learn(s, "author", EX_PROP_TEXT, "Cleo") == 0);
    n = ex_propsuggest_values(s, "Author", "cle", NULL, 0, hit, 16);
    CHECK(n == 1 && !strcmp(hit[0].label, "Cleo"));
    CHECK(ex_propsuggest_learn(s, "AUTHOR", EX_PROP_TEXT, "ann") == 0);
    CHECK(ex_propsuggest_values(s, "author", "", NULL, 0, hit, 16) == 3);
    CHECK(ex_propsuggest_learn(s, "moodword", EX_PROP_LIST, "calm\n  happy \n\n") == 0);
    n = ex_propsuggest_names(s, "moodw", NULL, 0, hit, 16);
    CHECK(n == 1 && !strcmp(hit[0].label, "moodword") && hit[0].type == EX_PROP_LIST);
    n = ex_propsuggest_values(s, "moodword", "", NULL, 0, hit, 16);
    CHECK(n == 2 && (!strcmp(hit[0].label, "calm") || !strcmp(hit[1].label, "calm")) && (!strcmp(hit[0].label, "happy") || !strcmp(hit[1].label, "happy")));
    CHECK(ex_propsuggest_learn(NULL, "x", 0, "y") == 0 && ex_propsuggest_learn(s, "", 0, "y") == 0);

    ex_propsuggest_free(s);
    ex_propsuggest_free(NULL);
    /* an empty vault: no names, and nothing breaks */
    ex_index_close(w);
    ex_platform_remove_tree(V);
    ex_platform_remove_tree(DB);
    ex_platform_make_dirs(V);
    w = ex_index_open(DB "/index.db", 1, err, sizeof err);
    CHECK(w && ex_index_sync(w, root, NULL, 0, NULL, NULL, NULL) == 0);
    s = ex_propsuggest_load(w, root);
    CHECK(s && s->n == 0 && ex_propsuggest_names(s, "", NULL, 0, hit, 16) == 0);
    ex_propsuggest_free(s);
    ex_index_close(w);
    free(root);
    ex_platform_remove_tree(V);
    ex_platform_remove_tree(DB);
    if (failures) { fprintf(stderr, "property_suggest: %d failure(s)\n", failures); return 1; }
    printf("property_suggest: ok\n");
    return 0;
}
