/* editor_cost: what the editor does for a frame must not repeat when nothing changed, and must not grow with the length of the note (ISSUES 102 and 103).
 * Counts of work (ExEditorStats), not clocks: a clock is a runner's, a count is ours. In live preview with soft wrap:
 *  - frames, and the calls the main loop makes at each pass (the caret's place), after nothing changed: no line is laid out again, the rows of the note are not added up again;
 *  - a typed character: a screenful of lines is laid out, the rows of the note are added up a few times, and no estimate is made again for the lines that did not change;
 *  - what is shown is still right: the syntax of the line the caret is in shows and the rest is hidden, and typed text is there. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "exhaust_ui.h"

static int failures;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

static ExUi *ui;
static ExWidget *root;

static void frame(void) { ex_ui_layout(ui, root, 1000, 700); ex_ui_draw(ui, root, 1); }

static ExDoc *make_doc(size_t lines) {
    size_t cap = lines * 170 + 64, n = 0, i;
    char *t = malloc(cap);
    ExDoc *d;
    for (i = 0; i < lines; i++) {
        if (i % 10 == 0) n += (size_t)snprintf(t + n, cap - n, "## Heading %zu\n", i);
        else n += (size_t)snprintf(t + n, cap - n, "Paragraph %zu with **bold** text and a [[link %zu]] and enough more words after it to make the line wrap at this narrow width of the editor.\n", i, i);
    }
    d = ex_doc_create(t, n);
    free(t);
    return d;
}

static void run(size_t lines) {
    ExRenderer *r = ex_ui_renderer(ui);
    ExDoc *doc = make_doc(lines);
    ExWidget *ed = ex_widget_editor(ui, doc, "cost");
    ExEditor *e;
    ExEditorStats s0, s1, s2;
    char shown[400], pre[100];
    size_t i, line = 7, start;
    float x, y, w, h;
    ed->width = ex_size_px(ui, 600); ed->height = ex_size_px(ui, 400);
    ex_widget_add(root, ed);
    e = ed->editor;
    ex_editor_set_mode(e, EX_EDITOR_LIVE);
    ex_editor_set_wrap(e, 1);
    ex_ui_set_focus(ui, ed);
    for (i = 0; i < 4; i++) frame();

    /* nothing changes: frames and the main loop's own calls cost no layout and no sum of the rows */
    ex_editor_stats(e, &s0);
    for (i = 0; i < 20; i++) frame();
    for (i = 0; i < 50; i++) ex_editor_caret_rect(e, r, &x, &y, &w, &h);
    ex_editor_stats(e, &s1);
    CHECK(s1.prefix_runs == s0.prefix_runs);
    CHECK(s1.layouts_built == s0.layouts_built);
    CHECK(s1.estimates == s0.estimates);
    CHECK(s1.layout_hits > s0.layout_hits);

    /* typing: the cost of a character is a screenful, not the note */
    start = ex_buffer_line_start(ex_doc_buffer(doc), 5);
    ex_doc_set_caret(doc, start + 3);
    frame(); frame();
    ex_editor_stats(e, &s1);
    for (i = 0; i < 10; i++) { ex_editor_text_input(e, "x", 1); frame(); }
    ex_editor_stats(e, &s2);
    CHECK(s2.layouts_built - s1.layouts_built <= 10 * 40);          /* about a screenful for each character, whatever the length of the note */
    CHECK(s2.prefix_runs - s1.prefix_runs <= 10 * 3);
    CHECK(s2.estimates - s1.estimates <= 100);                       /* it was about `lines` for each pass over the rows: a guess is made once for a line */
    ex_editor_line_display(e, r, 5, shown, sizeof shown);
    CHECK(strstr(shown, "Parxxxxxxxxxxagraph") != NULL);             /* what was typed is what is shown: a cached layout is not served for changed text */

    /* the syntax shows where the caret is: a layout kept for one selection is not served for another */
    ex_doc_set_caret(doc, 0);
    ex_editor_line_display(e, r, line, shown, sizeof shown);
    CHECK(strstr(shown, "**") == NULL && strstr(shown, "bold") != NULL);
    snprintf(pre, sizeof pre, "Paragraph %zu with **bo", line);
    ex_doc_set_caret(doc, ex_buffer_line_start(ex_doc_buffer(doc), line) + strlen(pre));
    ex_editor_line_display(e, r, line, shown, sizeof shown);
    CHECK(strstr(shown, "**bold**") != NULL);
    ex_doc_set_caret(doc, 0);
    ex_editor_line_display(e, r, line, shown, sizeof shown);
    CHECK(strstr(shown, "**") == NULL);

    /* a change in another line that leaves this line's text and the selections alone still has its layout built again: its Markdown may have changed (a line under it
     * that becomes a heading's underline). The key of the cache holds the document's version for that. */
    ex_editor_line_display(e, r, line, shown, sizeof shown);
    ex_editor_stats(e, &s1);
    {
        ExChange c;
        ExSel keep;
        c.offset = ex_buffer_line_start(ex_doc_buffer(doc), line + 2); c.remove_len = 0; c.text = "z"; c.text_len = 1;
        keep.anchor = keep.head = 0;
        ex_doc_apply(doc, &c, 1, 0, &keep, 1);
    }
    ex_editor_line_display(e, r, line, shown, sizeof shown);
    ex_editor_stats(e, &s2);
    CHECK(s2.layouts_built == s1.layouts_built + 1);

    ex_widget_remove(root, ed);
    ex_widget_free(ed);
    ex_doc_free(doc);
}

/* one long paragraph (ISSUES 151): its rows are worked out once for a layout and a width, not at every frame (a frame used to wrap every line on screen again,
 * which was most of a frame on a 300 KB paragraph), and a narrower editor or a typed character still gives new rows */
static void run_long(void) {
    ExRenderer *r = ex_ui_renderer(ui);
    size_t cap = 60000, n = 0, i;
    char *t = malloc(cap + 64), shown[200];
    ExDoc *doc;
    ExWidget *ed;
    ExEditor *e;
    ExEditorStats s0, s1;
    float h0, h1;
    while (n < cap) n += (size_t)snprintf(t + n, cap + 64 - n, "word%zu and **bold** text ", n % 997);
    doc = ex_doc_create(t, n);
    free(t);
    ed = ex_widget_editor(ui, doc, "long");
    ed->width = ex_size_px(ui, 600); ed->height = ex_size_px(ui, 400);
    ex_widget_add(root, ed);
    e = ed->editor;
    ex_editor_set_mode(e, EX_EDITOR_LIVE);
    ex_editor_set_wrap(e, 1);
    ex_ui_set_focus(ui, ed);
    ex_doc_set_caret(doc, 0);
    for (i = 0; i < 4; i++) frame();
    ex_editor_stats(e, &s0);
    for (i = 0; i < 20; i++) frame();
    ex_editor_stats(e, &s1);
    CHECK(s1.wrap_hits > s0.wrap_hits);                                          /* the frames asked for the rows... */
    CHECK(s1.wrap_lines - s1.wrap_hits == s0.wrap_lines - s0.wrap_hits);         /* ...and none was worked out again */
    {   /* the caret's place and a click there agree, at word starts across the rows on screen: the runs of a long line are found by halving (ll_x_of, ll_offset_at) */
        const char *text = NULL;
        char probe[4096];
        size_t len = ex_buffer_read(ex_doc_buffer(doc), 0, probe, sizeof probe - 1), at, tried = 0, agree = 0;
        float x, y, w, h;
        probe[len] = 0;
        text = probe;
        for (at = 1; at < len && tried < 60; at++) {
            ExSel got;
            if (text[at - 1] != ' ' || text[at] != 'w') continue;
            ex_doc_set_caret(doc, at);
            frame();
            ex_editor_caret_rect(e, r, &x, &y, &w, &h);
            if (y > 380.0f) continue;
            tried++;
            ex_editor_mouse(e, r, EX_MOUSE_DOWN, x + 1.0f, y + h * 0.5f, 0, 1);
            ex_editor_mouse(e, r, EX_MOUSE_UP, x + 1.0f, y + h * 0.5f, 0, 1);
            got = ex_doc_sel(doc, ex_doc_primary(doc));
            if (got.head == at) agree++;
            else fprintf(stderr, "click at the caret of %zu put it at %zu\n", at, got.head);
        }
        CHECK(tried >= 20 && agree == tried);
        ex_doc_set_caret(doc, 0);
        frame();
    }
    {   /* the caret moving through plain words of the paragraph lays nothing out again (ISSUES 151); into a bold span it does, and shows its marks */
        ExEditorStats a, b;
        size_t k, at = 0;
        for (k = 0; k < 4; k++) { ex_doc_set_caret(doc, 1 + k); frame(); }          /* in "word0 and **bold**": the first two words */
        ex_editor_stats(e, &a);
        for (k = 0; k < 3; k++) { ex_doc_set_caret(doc, 6 + k); frame(); ex_doc_set_caret(doc, 2 + k); frame(); }
        ex_editor_stats(e, &b);
        CHECK(b.layouts_built == a.layouts_built);
        {
            char probe[200];
            size_t len = ex_buffer_read(ex_doc_buffer(doc), 0, probe, sizeof probe - 1);
            probe[len] = 0;
            at = (size_t)(strstr(probe, "**bold") - probe) + 4;
        }
        ex_doc_set_caret(doc, at); frame();
        ex_editor_stats(e, &a);
        CHECK(a.layouts_built > b.layouts_built);
        ex_editor_line_display(e, r, 0, shown, sizeof shown);
        CHECK(strstr(shown, "**bold**") != NULL);
        ex_doc_set_caret(doc, 0); frame();
    }
    h0 = ex_editor_content_height(e, r);
    ed->width = ex_size_px(ui, 400);
    for (i = 0; i < 3; i++) frame();
    h1 = ex_editor_content_height(e, r);
    CHECK(h1 > h0 * 1.2f);                                                       /* narrower: more rows, not the rows kept for the old width */
    ex_editor_text_input(e, "Q", 1);
    frame();
    ex_editor_line_display(e, r, 0, shown, sizeof shown);
    CHECK(shown[0] == 'Q');
    ex_widget_remove(root, ed);
    ex_widget_free(ed);
    ex_doc_free(doc);
}

int main(void) {
    ExTheme theme;
    ExRenderer *r;
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    SDL_SetHint(SDL_HINT_RENDER_DRIVER, "software");
    CHECK(ex_theme_init_builtin(&theme, EX_THEME_DARK) == 0);
    r = ex_renderer_create("editor_cost", 1000, 700);
    ui = ex_ui_create(r, &theme, 16.0f);
    root = ex_widget_box(ui, 0, "root");
    root->width = ex_size_grow(); root->height = ex_size_grow();
    run(300);
    run(6000);
    run_long();
    ex_widget_free(root);
    ex_ui_free(ui); ex_theme_free(&theme); ex_renderer_destroy(r);
    if (failures) { fprintf(stderr, "%d check(s) failed\n", failures); return 1; }
    printf("ok\n");
    return 0;
}
