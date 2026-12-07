/* qa_module: the QA script commands of include/exhaust_qa.h on the sample window, with a stand-in host that records what the commands ask for.
 * The real program runs them through the .qa files in tests/qa (ctest -R qa_scenarios); this checks the matching, the waits and the failure messages. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "exhaust_qa.h"
#include "exhaust_ui.h"
#include "exhaust_platform.h"

static int failures;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

typedef struct Host { ExUi *ui; ExWidget *root; int nmouse; int kinds[16]; float xs[16], ys[16]; char typed[64]; char last_command[64]; char vault[1024]; } Host;
static ExUi *h_ui(void *u) { return ((Host *)u)->ui; }
static ExWidget *h_root(void *u) { return ((Host *)u)->root; }
static void h_mouse(void *u, int kind, float x, float y, int clicks) { Host *h = u; (void)clicks; if (h->nmouse < 16) { h->kinds[h->nmouse] = kind; h->xs[h->nmouse] = x; h->ys[h->nmouse] = y; h->nmouse++; } }
static void h_text(void *u, const char *s) { Host *h = u; strncat(h->typed, s, sizeof h->typed - strlen(h->typed) - 1); }
static int h_command(void *u, const char *id) { Host *h = u; snprintf(h->last_command, sizeof h->last_command, "%s", id); return strcmp(id, "app.known") == 0 ? 0 : -1; }
static void h_tab(void *u, const char **view, const char **mode, const char **path) { (void)u; *view = "note"; *mode = "live"; *path = "Home.md"; }
static const char *h_vault(void *u) { return ((Host *)u)->vault; }

/* Runs a line to its end (through the steps of a click or a wait) with a clock that moves 50 ms a step. */
static int run(ExQa *q, const char *line, uint64_t *now) {
    int r, guard = 0;
    uint64_t next;
    do { r = ex_qa_step(q, line, 7, *now, &next); *now = next > *now ? next : *now + 50; } while (r == EX_QA_AGAIN && ++guard < 1000);
    return r;
}

static void on_toggle(ExWidget *w, void *u) { (void)w; (void)u; }

int main(void) {
    const char *intro = "Welcome to Exhaust.\n\nType here.\n";
    ExTheme theme;
    ExRenderer *r;
    ExDoc *doc;
    ExWidget *editor;
    ExQa *q;
    ExQaHost host;
    Host h;
    uint64_t now = 1000;
    char *dump;

    /* matching alone */
    CHECK(ex_qa_target_matches("Settings", EX_A11Y_BUTTON, "Settings"));
    CHECK(!ex_qa_target_matches("Settings", EX_A11Y_BUTTON, "Settings page"));
    CHECK(ex_qa_target_matches("~settings", EX_A11Y_BUTTON, "Open Settings page"));
    CHECK(ex_qa_target_matches("button:~sett", EX_A11Y_BUTTON, "Open Settings"));
    CHECK(!ex_qa_target_matches("label:~sett", EX_A11Y_BUTTON, "Open Settings"));
    CHECK(ex_qa_target_matches("edit:Note text", EX_A11Y_TEXT_INPUT, "Note text"));
    CHECK(ex_qa_target_matches("tree-item", EX_A11Y_TREE_ITEM, "Anything"));
    CHECK(ex_qa_target_matches("a:b", EX_A11Y_LABEL, "a:b"));            /* a colon that does not follow a role is part of the name */

    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    SDL_SetHint(SDL_HINT_RENDER_DRIVER, "software");
    ex_theme_init_builtin(&theme, EX_THEME_DARK);
    r = ex_renderer_create("qa", 960, 600);
    if (!r) { fprintf(stderr, "renderer: %s\n", ex_render_error()); return 1; }
    memset(&h, 0, sizeof h);
    h.ui = ex_ui_create(r, &theme, 16.0f);
    doc = ex_doc_create(intro, strlen(intro));
    h.root = ex_sample_window(h.ui, doc, on_toggle, NULL, &editor);
    ex_ui_layout(h.ui, h.root, 960, 600);
    ex_ui_set_focus(h.ui, editor);
    {   /* a vault folder with one file */
        const char *tmp = SDL_GetBasePath();
        snprintf(h.vault, sizeof h.vault, "%sqa_module_vault", tmp ? tmp : "./");
        SDL_CreateDirectory(h.vault);
        {
            char p[1200];
            snprintf(p, sizeof p, "%s/Home.md", h.vault);
            CHECK(ex_platform_write_file_atomic(p, "# Home\n\nHello **world**\n", 25) == 0);
        }
    }
    memset(&host, 0, sizeof host);
    host.user = &h; host.ui = h_ui; host.root = h_root; host.mouse = h_mouse; host.text = h_text; host.command = h_command; host.tab = h_tab; host.vault = h_vault;
    q = ex_qa_create(&host);
    CHECK(q != NULL);

    /* widgets by name, role and focus */
    CHECK(run(q, "expect \"Note text\"", &now) == EX_QA_DONE);
    CHECK(run(q, "expect button:~light and dark", &now) == EX_QA_DONE);
    CHECK(run(q, "expect-not \"No such button\"", &now) == EX_QA_DONE);
    CHECK(run(q, "expect \"No such button\"", &now) == EX_QA_FAIL && strstr(ex_qa_error(q), "No such button"));
    CHECK(run(q, "expect ~theme", &now) == EX_QA_DONE);
    CHECK(run(q, "expect \"Switch theme\"", &now) == EX_QA_FAIL && strstr(ex_qa_error(q), "similar") && strstr(ex_qa_error(q), "Switch light and dark theme"));   /* a near name is offered */
    CHECK(run(q, "expect-count button 1", &now) == EX_QA_DONE);
    CHECK(run(q, "expect-count button 2", &now) == EX_QA_FAIL);
    CHECK(run(q, "expect-focus \"Note text\"", &now) == EX_QA_DONE);
    CHECK(run(q, "expect-focus button", &now) == EX_QA_FAIL && strstr(ex_qa_error(q), "Note text"));
    CHECK(run(q, "expect-value-has edit \"Type here\"", &now) == EX_QA_DONE);
    CHECK(run(q, "expect-value-lacks edit \"Type here\"", &now) == EX_QA_FAIL);
    CHECK(run(q, "expect-value focus \"Welcome to Exhaust.\\n\\nType here.\\n\"", &now) == EX_QA_DONE);   /* escapes in quoted text */

    /* a click: a move, a press and a release at the centre of the button */
    h.nmouse = 0;
    CHECK(run(q, "click button:~theme", &now) == EX_QA_DONE);
    CHECK(h.nmouse == 3);
    if (h.nmouse == 3) {
        ExA11yTree *t = ex_a11y_create();
        ExA11yInfo in;
        uint64_t order[4];
        ex_ui_a11y_sync(h.ui, h.root, t);
        ex_a11y_focus_order(t, order, 4);
        ex_a11y_get(t, order[0], &in);
        CHECK(h.kinds[0] == EX_QA_MOUSE_MOVE && h.kinds[1] == EX_QA_MOUSE_DOWN && h.kinds[2] == EX_QA_MOUSE_UP);
        CHECK(h.xs[1] > in.x && h.xs[1] < in.x + in.w && h.ys[1] > in.y && h.ys[1] < in.y + in.h);
        ex_a11y_free(t);
    }
    h.nmouse = 0;
    CHECK(run(q, "dclick \"Note text\"", &now) == EX_QA_DONE && h.nmouse == 5);
    CHECK(run(q, "click \"Nothing like it\"", &now) == EX_QA_FAIL);

    /* typing, commands, the tab */
    CHECK(run(q, "type h\xC3\xA9 llo", &now) == EX_QA_DONE && strcmp(h.typed, "h\xC3\xA9 llo") == 0);
    CHECK(run(q, "command app.known", &now) == EX_QA_DONE);
    CHECK(run(q, "command app.unknown", &now) == EX_QA_FAIL && strstr(ex_qa_error(q), "does not exist"));
    CHECK(run(q, "expect-view note", &now) == EX_QA_DONE);
    CHECK(run(q, "expect-mode reading", &now) == EX_QA_FAIL && strstr(ex_qa_error(q), "live"));
    CHECK(run(q, "expect-path Home.md", &now) == EX_QA_DONE);

    /* files */
    CHECK(run(q, "expect-file Home.md", &now) == EX_QA_DONE);
    CHECK(run(q, "expect-no-file Away.md", &now) == EX_QA_DONE);
    CHECK(run(q, "expect-file-has Home.md **world**", &now) == EX_QA_DONE);
    CHECK(run(q, "expect-file-has Home.md \"# Home\\n\\nHello\"", &now) == EX_QA_DONE);
    CHECK(run(q, "expect-file-lacks Home.md world", &now) == EX_QA_FAIL && strstr(ex_qa_error(q), "Hello"));
    CHECK(run(q, "expect-file-is Home.md \"# Home\\n\\nHello **world**\\n\"", &now) == EX_QA_DONE);

    /* waits: a wait that comes true at once, one that times out (and how long it waited), and within around a check */
    {
        uint64_t t0 = now;
        CHECK(run(q, "wait-for \"Note text\" 1000", &now) == EX_QA_DONE && now - t0 < 200);
        t0 = now;
        CHECK(run(q, "wait-for \"Never shown\" 500", &now) == EX_QA_FAIL && now - t0 >= 500 && strstr(ex_qa_error(q), "after 500 ms"));
        t0 = now;
        CHECK(run(q, "within 400 expect-file Away.md", &now) == EX_QA_FAIL && now - t0 >= 400);
        CHECK(run(q, "within 400 expect-file Home.md", &now) == EX_QA_DONE);
        CHECK(run(q, "within 400 click x", &now) == EX_QA_FAIL && strstr(ex_qa_error(q), "not a check"));
        CHECK(run(q, "wait-gone \"Never shown\"", &now) == EX_QA_DONE);
    }

    /* comments, blank lines and the words the program handles itself */
    CHECK(run(q, "# a comment", &now) == EX_QA_DONE);
    CHECK(run(q, "", &now) == EX_QA_DONE);
    CHECK(run(q, "wait 100", &now) == EX_QA_UNKNOWN);
    CHECK(run(q, "key enter", &now) == EX_QA_UNKNOWN);
    CHECK(ex_qa_checks(q) >= 18);

    dump = ex_qa_dump(q);
    CHECK(dump && strstr(dump, "text-input \"Note text\"") && strstr(dump, "[focused]") && strstr(dump, "= \"Welcome to Exhaust."));
    free(dump);

    {
        char p[1200];
        snprintf(p, sizeof p, "%s/Home.md", h.vault);
        SDL_RemovePath(p);
        SDL_RemovePath(h.vault);
    }
    ex_qa_free(q);
    ex_widget_free(h.root);
    ex_doc_free(doc);
    ex_ui_free(h.ui);
    ex_theme_free(&theme);
    ex_renderer_destroy(r);
    if (failures) { fprintf(stderr, "%d check(s) failed\n", failures); return 1; }
    printf("qa_module: ok\n");
    return 0;
}
