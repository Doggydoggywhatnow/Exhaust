/* a11y_wrapper: a tree built through the wrapper reads back with the same roles,
 * names and parents; the widget tree maps to exactly one node per widget; the
 * snapshot and (when AccessKit is built in) the AccessKit update carry every node. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "exhaust_a11y.h"
#include "exhaust_platform.h"
#include "exhaust_ui.h"

#ifdef EX_HAVE_A11Y
#include "accesskit.h"
#endif

static int failures;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

static void test_tree(void) {
    ExA11yTree *t = ex_a11y_create();
    ExA11yInfo in;
    uint64_t order[8];
    char *dump;
    CHECK(ex_a11y_set_node(t, 1, 0, EX_A11Y_WINDOW, "Exhaust") == 0 && ex_a11y_root(t) == 1);
    CHECK(ex_a11y_set_node(t, 2, 1, EX_A11Y_GROUP, "Sidebar") == 0);
    CHECK(ex_a11y_set_node(t, 3, 2, EX_A11Y_BUTTON, "New note") == 0);
    CHECK(ex_a11y_set_node(t, 4, 1, EX_A11Y_TEXT_INPUT, "Note text") == 0);
    CHECK(ex_a11y_set_node(t, 5, 2, EX_A11Y_LABEL, "Files") == 0);
    CHECK(ex_a11y_count(t) == 5);

    CHECK(ex_a11y_get(t, 3, &in) == 0 && in.parent == 2 && in.role == EX_A11Y_BUTTON && strcmp(in.name, "New note") == 0 && in.child_count == 0);
    CHECK(ex_a11y_get(t, 1, &in) == 0 && in.parent == 0 && in.child_count == 2 && ex_a11y_child(t, 1, 0) == 2 && ex_a11y_child(t, 1, 1) == 4);
    CHECK(ex_a11y_child(t, 2, 0) == 3 && ex_a11y_child(t, 2, 1) == 5 && ex_a11y_child(t, 2, 2) == 0);
    CHECK(ex_a11y_get(t, 99, &in) == -1);

    /* bad requests change nothing */
    CHECK(ex_a11y_set_node(t, 0, 1, EX_A11Y_GROUP, "zero id") == -1);
    CHECK(ex_a11y_set_node(t, 6, 77, EX_A11Y_GROUP, "no such parent") == -1);
    CHECK(ex_a11y_set_node(t, 7, 0, EX_A11Y_GROUP, "second root") == -1);
    CHECK(ex_a11y_set_node(t, 2, 3, EX_A11Y_GROUP, "cycle") == -1);   /* 3 is below 2 */
    CHECK(ex_a11y_set_node(t, 2, 2, EX_A11Y_GROUP, "self") == -1);
    CHECK(ex_a11y_set_node(t, 6, 1, (ExA11yRole)99, "bad role") == -1);
    CHECK(ex_a11y_count(t) == 5);

    /* actions, value, bounds, focus */
    CHECK(ex_a11y_set_focus(t, 3) == -1);                       /* cannot take focus yet */
    CHECK(ex_a11y_set_actions(t, 3, EX_A11Y_ACTION_CLICK | EX_A11Y_ACTION_FOCUS) == 0);
    CHECK(ex_a11y_set_actions(t, 4, EX_A11Y_ACTION_FOCUS) == 0);
    CHECK(ex_a11y_set_bounds(t, 3, 10, 20, 100, 30) == 0 && ex_a11y_set_value(t, 4, "hello") == 0);
    CHECK(ex_a11y_get(t, 3, &in) == 0 && in.x == 10 && in.y == 20 && in.w == 100 && in.h == 30 && in.actions == 3);
    CHECK(ex_a11y_get(t, 4, &in) == 0 && strcmp(in.value, "hello") == 0);
    CHECK(ex_a11y_set_focus(t, 4) == 0 && ex_a11y_focus(t) == 4);
    CHECK(ex_a11y_focus_order(t, order, 8) == 2 && order[0] == 3 && order[1] == 4);

    /* renaming and moving */
    CHECK(ex_a11y_set_node(t, 3, 1, EX_A11Y_BUTTON, "Create note") == 0);
    CHECK(ex_a11y_get(t, 3, &in) == 0 && in.parent == 1 && strcmp(in.name, "Create note") == 0);
    CHECK(ex_a11y_child(t, 2, 0) == 5 && ex_a11y_child(t, 1, 2) == 3);
    CHECK(ex_a11y_focus_order(t, order, 8) == 2 && order[0] == 4 && order[1] == 3); /* tree order changed */

    dump = ex_a11y_dump(t);
    CHECK(dump && strstr(dump, "window \"Exhaust\"\n  group \"Sidebar\"\n    label \"Files\"\n  text-input \"Note text\" [focusable] [focused] value=\"hello\"\n  button \"Create note\" [click] [focusable]\n") == dump);
    free(dump);

    /* removing a node removes its subtree and the focus if it was inside */
    CHECK(ex_a11y_remove(t, 4) == 0 && ex_a11y_focus(t) == 0 && ex_a11y_count(t) == 4);
    CHECK(ex_a11y_remove(t, 2) == 0 && ex_a11y_count(t) == 2 && ex_a11y_get(t, 5, &in) == -1);
    CHECK(ex_a11y_remove(t, 99) == -1);
    CHECK(ex_a11y_remove(t, 1) == 0 && ex_a11y_count(t) == 0 && ex_a11y_root(t) == 0);
    CHECK(ex_a11y_set_node(t, 1, 0, EX_A11Y_WINDOW, "again") == 0);   /* a new root is allowed after that */
    ex_a11y_free(t);
}

static int clicks;
static void on_click(ExWidget *w, void *u) { (void)w; (void)u; clicks++; }

static void test_widgets(void) {
    ExTheme theme;
    ExRenderer *r;
    ExUi *ui;
    ExDoc *doc = ex_doc_create("text", 4);
    ExWidget *root, *box, *label, *button, *editor;
    ExA11yTree *t = ex_a11y_create();
    ExA11yInfo in;
    size_t before;

    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    SDL_SetHint(SDL_HINT_RENDER_DRIVER, "software");
    ex_theme_init_builtin(&theme, EX_THEME_DARK);
    r = ex_renderer_create("a11y", 400, 300);
    ui = ex_ui_create(r, &theme, 16.0f);
    root = ex_widget_box(ui, 1, "Exhaust");
    root->role = EX_ROLE_WINDOW;
    root->width = ex_size_grow(); root->height = ex_size_grow();
    box = ex_widget_box(ui, 0, "Toolbar");
    label = ex_widget_label(ui, "Status line");
    button = ex_widget_button(ui, "Save", on_click, NULL);
    editor = ex_widget_editor(ui, doc, "Note text");
    ex_widget_add(box, label);
    ex_widget_add(box, button);
    ex_widget_add(root, box);
    ex_widget_add(root, editor);
    ex_ui_layout(ui, root, 400, 300);
    ex_ui_set_focus(ui, editor);

    /* exactly one node for each widget, with the widget's id */
    CHECK(ex_ui_a11y_sync(ui, root, t) == 0);
    CHECK(ex_a11y_count(t) == ex_widget_count(root) && ex_a11y_count(t) == 5);
    CHECK(ex_a11y_root(t) == root->id);
    CHECK(ex_a11y_get(t, root->id, &in) == 0 && in.role == EX_A11Y_WINDOW && strcmp(in.name, "Exhaust") == 0 && in.parent == 0 && in.child_count == 2);
    CHECK(ex_a11y_get(t, box->id, &in) == 0 && in.role == EX_A11Y_GROUP && in.parent == root->id && in.child_count == 2);
    CHECK(ex_a11y_get(t, label->id, &in) == 0 && in.role == EX_A11Y_LABEL && strcmp(in.name, "Status line") == 0 && in.parent == box->id && in.actions == 0);
    CHECK(ex_a11y_get(t, button->id, &in) == 0 && in.role == EX_A11Y_BUTTON && strcmp(in.name, "Save") == 0 &&
          in.actions == (EX_A11Y_ACTION_CLICK | EX_A11Y_ACTION_FOCUS) && in.w > 0 && in.h > 0);
    CHECK(ex_a11y_get(t, editor->id, &in) == 0 && in.role == EX_A11Y_TEXT_INPUT && strcmp(in.name, "Note text") == 0 &&
          strcmp(in.value, "text") == 0 && in.parent == root->id && (in.actions & EX_A11Y_ACTION_FOCUS) && !(in.actions & EX_A11Y_ACTION_CLICK));
    CHECK(ex_a11y_focus(t) == editor->id);
    {
        uint64_t order[8];
        CHECK(ex_a11y_focus_order(t, order, 8) == 2 && order[0] == button->id && order[1] == editor->id);
    }

    /* changes show up on the next sync: text, focus, new widget, removed widget */
    ex_ui_set_focus(ui, button);
    ex_doc_set_caret(doc, 4);
    ex_ui_text_input(ui, "x", 1);          /* focus is on the button, so the text does not change */
    ex_ui_set_focus(ui, editor);
    ex_ui_text_input(ui, "!", 1);
    ex_widget_set_text(label, "Saved");
    CHECK(ex_ui_a11y_sync(ui, root, t) == 0);
    CHECK(ex_a11y_get(t, editor->id, &in) == 0 && strcmp(in.value, "text!") == 0);
    CHECK(ex_a11y_get(t, label->id, &in) == 0 && in.role == EX_A11Y_LABEL);
    {
        ExWidget *extra = ex_widget_button(ui, "Undo", on_click, NULL);
        ex_widget_add(box, extra);
        ex_ui_layout(ui, root, 400, 300);
        before = ex_a11y_count(t);
        CHECK(ex_ui_a11y_sync(ui, root, t) == 0 && ex_a11y_count(t) == before + 1 && ex_a11y_get(t, extra->id, &in) == 0 && in.parent == box->id);
    }
    /* a node whose widget is gone is removed by the next sync */
    {
        ExWidget *w = box->first_child, *prev = NULL;
        uint64_t gone = button->id;
        while (w && w != button) { prev = w; w = w->next; }
        if (prev) prev->next = button->next; else box->first_child = button->next;
        if (box->last_child == button) box->last_child = prev;
        button->next = NULL; button->parent = NULL;
        CHECK(ex_ui_a11y_sync(ui, root, t) == 0 && ex_a11y_get(t, gone, &in) == -1 && ex_a11y_count(t) == ex_widget_count(root));
        ex_widget_free(button);
    }

    /* a hidden widget has no node, is skipped by Tab, and comes back when shown */
    {
        ExWidget *tgt = box->first_child; /* "Status line" label has no focus; use the editor for the focus order */
        size_t cnt = ex_a11y_count(t);
        (void)tgt;
        editor->hidden = 1;
        CHECK(ex_ui_a11y_sync(ui, root, t) == 0 && ex_a11y_get(t, editor->id, &in) == -1 && ex_a11y_count(t) == cnt - 1);
        editor->hidden = 0;
        ex_ui_layout(ui, root, 400, 300);
        CHECK(ex_ui_a11y_sync(ui, root, t) == 0 && ex_a11y_get(t, editor->id, &in) == 0 && ex_a11y_count(t) == cnt);
    }

    /* the snapshot for the operating system's thread is a faithful copy */
    {
        ExA11ySnapshot *s = ex_a11y_snapshot(t), *s2;
        CHECK(s && ex_a11y_snapshot_count(s) == ex_a11y_count(t));
        s2 = ex_a11y_snapshot_ref(s);
        ex_a11y_snapshot_unref(s);
        ex_a11y_set_node(t, 9999, root->id, EX_A11Y_GROUP, "later change");      /* does not affect the copy */
        CHECK(ex_a11y_snapshot_count(s2) == ex_a11y_count(t) - 1);
#ifdef EX_HAVE_A11Y
        {
            struct accesskit_tree_update *u = ex_a11y_build_update(s2);
            char *text;
            CHECK(u != NULL);
            if (u) {
                text = accesskit_tree_update_debug(u);
                CHECK(text && strstr(text, "Note text") != NULL && strstr(text, "Toolbar") != NULL && strstr(text, "Undo") != NULL);
                CHECK(text && strstr(text, "text!") != NULL);
                if (text) accesskit_string_free(text);
                accesskit_tree_update_free(u);
            }
        }
#endif
        ex_a11y_snapshot_unref(s2);
    }

    ex_widget_free(root);
    ex_a11y_free(t);
    ex_doc_free(doc);
    ex_ui_free(ui);
    ex_theme_free(&theme);
    ex_renderer_destroy(r);
}

/* Rows of a list are nodes with no widget of their own: a screen reader presses one with its click action and the row is activated as Enter would (R2). Ids of two lists
 * never meet, also when a widget's id is past 65535 (the old ids were widget * 65536 + row and ran into the other kind of row after that). */
static struct { int calls; size_t row; ExWidget *w; } g_act;
static void on_row(ExWidget *w, size_t row, void *user) { (void)user; g_act.calls++; g_act.row = row; g_act.w = w; }

static void test_row_press(void) {
    ExTheme theme;
    ExRenderer *r;
    ExUi *ui;
    ExWidget *root, *a, *b, *junk;
    ExA11yTree *t = ex_a11y_create();
    ExListHandlers h;
    ExListRow row;
    uint64_t ida, idb;
    ExA11yInfo in;
    int i;
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    SDL_SetHint(SDL_HINT_RENDER_DRIVER, "software");
    ex_theme_init_builtin(&theme, EX_THEME_DARK);
    r = ex_renderer_create("a11y rows", 400, 300);
    ui = ex_ui_create(r, &theme, 16.0f);
    for (i = 0; i < 70000; i++) { junk = ex_widget_box(ui, 0, "junk"); ex_widget_free(junk); }      /* widget ids past 65535, as in a long session */
    root = ex_widget_box(ui, 1, "Exhaust");
    root->role = EX_ROLE_WINDOW;
    root->width = ex_size_grow(); root->height = ex_size_grow();
    a = ex_widget_list(ui, "First list");
    b = ex_widget_list(ui, "Second list");
    memset(&h, 0, sizeof h);
    h.activate = on_row;
    ex_list_set_handlers(a, &h);
    ex_list_set_handlers(b, &h);
    memset(&row, 0, sizeof row);
    row.text = "one"; ex_list_add(a, &row); ex_list_add(b, &row);
    row.text = "two"; ex_list_add(a, &row); ex_list_add(b, &row);
    row.text = "three"; ex_list_add(a, &row); ex_list_add(b, &row);
    ex_widget_add(root, a);
    ex_widget_add(root, b);
    ex_ui_layout(ui, root, 400, 300);
    CHECK(a->id > 65535 && b->id > 65535);
    CHECK(ex_ui_a11y_sync(ui, root, t) == 0);
    CHECK(ex_a11y_count(t) == 1 + 2 + 6);                          /* the window, two lists, three rows each: no row replaced another */
    ida = ex_a11y_child(t, a->id, 2);
    idb = ex_a11y_child(t, b->id, 1);
    CHECK(ida != 0 && idb != 0 && ida != idb);
    CHECK(ex_a11y_get(t, ida, &in) == 0 && strcmp(in.name, "three") == 0 && (in.actions & EX_A11Y_ACTION_CLICK));
    memset(&g_act, 0, sizeof g_act);
    CHECK(ex_ui_a11y_action(ui, root, ida, EX_A11Y_ACTION_CLICK) == 0);
    CHECK(g_act.calls == 1 && g_act.row == 2 && g_act.w == a);   /* the right row of the right list */
    CHECK(ex_ui_a11y_action(ui, root, idb, EX_A11Y_ACTION_CLICK) == 0);
    CHECK(g_act.calls == 2 && g_act.row == 1 && g_act.w == b);
    CHECK(ex_ui_a11y_action(ui, root, ida, EX_A11Y_ACTION_FOCUS) == -1);   /* a row cannot be focused by the reader */
    ex_list_clear(a);                                              /* the rows go: a press on a gone row is refused, not a crash */
    CHECK(ex_ui_a11y_action(ui, root, ida, EX_A11Y_ACTION_CLICK) == -1 && g_act.calls == 2);
    CHECK(ex_ui_a11y_action(ui, root, 0x7fffffffffffffffull, EX_A11Y_ACTION_CLICK) == -1);
    CHECK(ex_ui_a11y_sync(ui, root, t) == 0 && ex_a11y_count(t) == 1 + 2 + 3);
    ex_widget_free(root);
    ex_a11y_free(t);
    ex_ui_free(ui);
    ex_theme_free(&theme);
    ex_renderer_destroy(r);
}

/* Keeping the tree in step with the widgets looked up each node's widget among all the widgets (quadratic: the stale-node pass). 100,000 widgets are synced twice, the second
 * time with every node already there, in a bounded amount of CPU time. */
static void test_sync_scale(void) {
    ExTheme theme;
    ExRenderer *r;
    ExUi *ui;
    ExWidget *root;
    ExA11yTree *t = ex_a11y_create();
    double t0, ms, first;
    int i;
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    SDL_SetHint(SDL_HINT_RENDER_DRIVER, "software");
    ex_theme_init_builtin(&theme, EX_THEME_DARK);
    r = ex_renderer_create("a11y scale", 400, 300);
    ui = ex_ui_create(r, &theme, 16.0f);
    root = ex_widget_box(ui, 1, "Exhaust");
    root->role = EX_ROLE_WINDOW;
    for (i = 0; i < 100000; i++) ex_widget_add(root, ex_widget_label(ui, "row"));
    t0 = ex_platform_work_ms();
    CHECK(ex_ui_a11y_sync(ui, root, t) == 0);                     /* the first sync makes every node: work that grows in a line with the widgets */
    first = ex_platform_work_ms() - t0;
    CHECK(ex_a11y_count(t) == 100001);
    t0 = ex_platform_work_ms();
    CHECK(ex_ui_a11y_sync(ui, root, t) == 0);
    ms = ex_platform_work_ms() - t0;
    fprintf(stderr, "100,000 widgets: first sync %.1f ms of CPU, the second %.1f ms\n", first, ms);
    CHECK(ex_a11y_count(t) == 100001);
    CHECK(ms < 3.0 * first + 20.0);                               /* a ratio, so a slow machine or a build with sanitizers does not matter: with the walk over every id for each node the second sync took 1.3 s against 0.1 s for the first */
    ex_widget_free(root);
    ex_a11y_free(t);
    ex_ui_free(ui);
    ex_theme_free(&theme);
    ex_renderer_destroy(r);
}

/* The id table of the tree (R2; the search was a walk over every node, so building a tree of thousands cost seconds of the interface thread). The tree is checked
 * against a plain model through a long random run of adds, moves and removals, and 60,000 nodes are built in a bounded amount of CPU time. */
#define MODEL_N 400
static void test_tree_table(void) {
    ExA11yTree *t = ex_a11y_create();
    uint64_t parent_of[MODEL_N + 1];                 /* the model: the parent of each id, or (uint64_t)-1 for "not in the tree" */
    uint64_t id, i;
    unsigned seed = 12345;
    size_t live = 0;
    double t0, ms;
    for (id = 0; id <= MODEL_N; id++) parent_of[id] = (uint64_t)-1;
    CHECK(ex_a11y_set_node(t, 1, 0, EX_A11Y_WINDOW, "root") == 0);
    parent_of[1] = 0; live = 1;
    for (i = 0; i < 20000; i++) {
        uint64_t a, b;
        ExA11yInfo in;
        int op, r;
        seed = seed * 1103515245u + 12345u;
        a = 2 + (seed >> 8) % (MODEL_N - 1);
        seed = seed * 1103515245u + 12345u;
        b = 1 + (seed >> 8) % MODEL_N;
        op = (int)((seed >> 4) % 5);
        if (op <= 2) {                                    /* add a under b, or move it there */
            r = ex_a11y_set_node(t, a, b, EX_A11Y_GROUP, "n");
            if (r == 0) { if (parent_of[a] == (uint64_t)-1) live++; parent_of[a] = b; }
            else CHECK(parent_of[b] == (uint64_t)-1 || b == a || parent_of[a] != (uint64_t)-1);      /* refused: no parent, itself, or under its own child */
        } else if (op == 3) {                             /* remove a and everything under it */
            r = ex_a11y_remove(t, a);
            CHECK((r == 0) == (parent_of[a] != (uint64_t)-1));
            if (r == 0) {
                uint64_t k;
                int changed = 1;
                parent_of[a] = (uint64_t)-1;
                while (changed) {                          /* the model drops what hung under it, however deep */
                    changed = 0;
                    for (k = 2; k <= MODEL_N; k++) if (parent_of[k] != (uint64_t)-1 && parent_of[k] != 0 && parent_of[parent_of[k]] == (uint64_t)-1) { parent_of[k] = (uint64_t)-1; changed = 1; }
                }
            }
        } else {
            CHECK((ex_a11y_get(t, a, &in) == 0) == (parent_of[a] != (uint64_t)-1));
        }
        if (i % 500 == 0) {                               /* now and then every id is compared with the model */
            uint64_t k;
            size_t n = 0;
            for (k = 1; k <= MODEL_N; k++) {
                int have = ex_a11y_get(t, k, &in) == 0;
                CHECK(have == (parent_of[k] != (uint64_t)-1));
                if (have) { n++; CHECK(in.parent == parent_of[k]); }
            }
            CHECK(ex_a11y_count(t) == n);
        }
    }
    (void)live;
    ex_a11y_free(t);

    {   /* four times the nodes should take about four times as long (a hash table), not sixteen times (a walk over every node for each one): a ratio, so a slow machine does not matter.
         * Each size is built again until 200 ms of CPU have gone by and the time of one build is the average: Windows counts a thread's CPU time in ticks of
         * about 15.6 ms, so one build of 15,000 nodes read as 0 ms and one of 60,000 as two ticks (CI of 67d91f7) */
        double t15 = 0, t60 = 0, spent;
        int rounds, size;
        for (size = 0; size < 2; size++) {
            unsigned last = size ? 60001u : 15001u;
            rounds = 0; spent = 0;
            while (spent < 200.0 && rounds < 1000) {
                t = ex_a11y_create();
                CHECK(ex_a11y_set_node(t, 1, 0, EX_A11Y_WINDOW, "root") == 0);
                t0 = ex_platform_work_ms();
                for (id = 2; id <= last; id++) if (ex_a11y_set_node(t, id, id < 200 ? 1 : 2 + (id % 150), EX_A11Y_LIST_ITEM, "row") != 0) { CHECK(0); break; }
                spent += ex_platform_work_ms() - t0;
                rounds++;
                if (spent < 200.0 && rounds < 1000) ex_a11y_free(t);
            }
            if (size) t60 = spent / rounds; else { t15 = spent / rounds; ex_a11y_free(t); }
        }
        fprintf(stderr, "15,000 nodes built in %.2f ms of CPU, 60,000 in %.2f ms (each the average of builds that took 200 ms together)\n", t15, t60);
        CHECK(ex_a11y_count(t) == 60001);
        CHECK(t60 < 8.0 * t15 + 20.0);                    /* with the walk over every node it was 4.9 s against 0.3 s */
        ex_a11y_free(t);
    }
    (void)ms;
}

int main(void) {
    test_tree();
    test_tree_table();
    test_row_press();
    test_sync_scale();
    test_widgets();
    SDL_Quit();
    return failures ? 1 : 0;
}
