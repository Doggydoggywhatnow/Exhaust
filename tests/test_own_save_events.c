/* own_save_events: the file watcher reports our own atomic saves too (the note's rename, and the temporary file beside it). Those must not make the
 * interface read the whole vault again (a TREE_CHANGED event: a rescan on the interface thread, an index sync, every open picture read again).
 * What must still raise it: a path that is not an open note, an open note that went away, and (because the explorer's order depends on the time of
 * the last change) an open note when the tree is sorted by that time. ISSUES 101. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "exhaust_notes.h"
#include "exhaust_platform.h"
#include "exhaust_vault.h"

static int failures;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

#define ROOT "own_save_test/vault"
#define DATA "own_save_test/data"

static uint64_t g_now;
static uint64_t fake_clock(void *u) { (void)u; return g_now; }

/* a watcher backend the test feeds by hand */
static char g_q[16][300];
static int g_qn, g_qhead;
static void *fb_start(const char *root) { (void)root; return (void *)1; }
static int fb_read(void *c, char *rel, size_t cap) { (void)c; if (g_qhead >= g_qn) return 0; snprintf(rel, cap, "%s", g_q[g_qhead++]); return 1; }
static void fb_stop(void *c) { (void)c; }
static const ExWatchBackend FAKE = {"fake", fb_start, fb_read, fb_stop};
static void inject(const char *rel) { if (g_qn < 16) snprintf(g_q[g_qn++], sizeof g_q[0], "%s", rel); }

typedef struct Seen { int saved, tree, reloaded, conflict, failed; } Seen;
static Seen drain(ExNotes *m) {
    Seen s;
    ExNoteEvent ev;
    memset(&s, 0, sizeof s);
    while (ex_notes_poll_event(m, &ev)) {
        if (ev.kind == EX_NOTE_EVENT_SAVED) s.saved++;
        else if (ev.kind == EX_NOTE_EVENT_TREE_CHANGED) s.tree++;
        else if (ev.kind == EX_NOTE_EVENT_RELOADED) s.reloaded++;
        else if (ev.kind == EX_NOTE_EVENT_CONFLICT) s.conflict++;
        else if (ev.kind == EX_NOTE_EVENT_SAVE_FAILED) s.failed++;
    }
    return s;
}
static void tick_a_few(ExNotes *m) { int i; for (i = 0; i < 5; i++) { ex_notes_tick(m); SDL_Delay(2); } }

static int is_clean(ExNote *n, ExNotes *m) {
    int i;
    for (i = 0; i < 1000; i++) { ex_notes_tick(m); if (!ex_note_dirty(n)) return 1; SDL_Delay(5); }
    return 0;
}

static void put(const char *rel, const char *text) {
    char p[400];
    snprintf(p, sizeof p, ROOT "/%s", rel);
    CHECK(ex_platform_write_file_atomic(p, text, strlen(text)) == 0);
}

int main(void) {
    ExVault *v;
    ExNotes *m;
    ExNotesConfig cfg;
    ExNote *a, *b;
    ExOpenResult res;
    ExChange c;
    Seen s;

    ex_platform_remove_tree("own_save_test");
    ex_platform_make_dirs(ROOT);
    ex_platform_make_dirs(DATA);
    put("a.md", "one\n");
    put("b.md", "two\n");
    v = ex_vault_open(ROOT);
    CHECK(v != NULL);
    if (!v) return 1;
    memset(&cfg, 0, sizeof cfg);
    cfg.data_dir = DATA; cfg.clock = fake_clock; cfg.watch_backend = &FAKE; cfg.poll_ms = 50;
    m = ex_notes_create(v, &cfg);
    CHECK(m != NULL);
    if (!m) return 1;
    a = ex_notes_open(m, "a.md", &res);
    CHECK(a != NULL);
    if (!a) return 1;

    /* type, let the autosave write the note, and let the watcher report it as it would: the note and the temporary file of the atomic save */
    c.offset = 0; c.remove_len = 0; c.text = "x"; c.text_len = 1;
    ex_doc_apply(ex_note_doc(a), &c, 1, 0, NULL, 0);
    g_now += 1500;
    CHECK(is_clean(a, m));
    s = drain(m);
    CHECK(s.saved == 1);
    inject("a.md.exhaust-tmp-4242");
    inject("a.md");
    tick_a_few(m);
    s = drain(m);
    CHECK(s.tree == 0);                              /* the bug: this was 1, and each one cost a rescan of the vault */
    CHECK(s.reloaded == 0 && s.conflict == 0 && s.failed == 0);   /* the note itself was still looked at, and it is what we wrote */

    /* a file we do not hold open: the tree and the index must look */
    inject("b.md");
    tick_a_few(m);
    s = drain(m);
    CHECK(s.tree == 1);

    /* a path we cannot tell about (events were lost): look */
    inject("");
    tick_a_few(m);
    s = drain(m);
    CHECK(s.tree == 1);

    /* an open note that was deleted outside: the explorer must forget it (nothing else reports it now) */
    ex_platform_remove_tree(ROOT "/a.md");
    inject("a.md");
    tick_a_few(m);
    s = drain(m);
    CHECK(s.tree >= 1);

    /* an outside edit of an open note is still read (the text changes), without a rescan */
    b = ex_notes_open(m, "b.md", &res);
    CHECK(b != NULL);
    if (b) {
        char *t;
        put("b.md", "two, changed outside\n");
        inject("b.md");
        tick_a_few(m);
        s = drain(m);
        t = ex_buffer_text(ex_doc_buffer(ex_note_doc(b)), NULL);
        CHECK(s.tree == 0 && s.reloaded == 1);
        CHECK(t && strcmp(t, "two, changed outside\n") == 0);
        free(t);

        /* sorted by the time of the last change, an edit of a note moves it in the explorer: then the tree is read again */
        {
            ExVaultOptions vo;
            ex_vault_get_options(v, &vo);
            vo.sort_by = EX_SORT_MODIFIED;
            ex_vault_set_options(v, &vo);
        }
        inject("b.md");
        tick_a_few(m);
        s = drain(m);
        CHECK(s.tree == 1);
    }

    ex_notes_destroy(m);
    ex_vault_close(v);
    if (failures) { fprintf(stderr, "own_save_events: %d failure(s)\n", failures); return 1; }
    printf("own_save_events: ok\n");
    return 0;
}
