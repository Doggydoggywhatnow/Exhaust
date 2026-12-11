/* reading_mode_folding: folding collapses and expands the right ranges. Headings fold up to the next heading
 * of the same or a higher level, list items fold their continuation and nested items, MORE and LESS work level by
 * level, the caret skips hidden lines and opens a fold it lands in, folds follow the edits, and no text changes. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "exhaust_editor.h"
#include "exhaust_render.h"
#include "exhaust_text.h"
#include "exhaust_theme.h"

static int failures;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

static const char *NOTE =
    "# One\nintro\n## Two\na\nb\n## Three\nc\n# Four\n- item\n  continued\n  - nested\n    more\n- second\n";
/* lines: 0 # One, 1 intro, 2 ## Two, 3 a, 4 b, 5 ## Three, 6 c, 7 # Four, 8 - item, 9 continued, 10 - nested, 11 more, 12 - second, 13 (empty) */

static int hidden_set(ExEditor *e, const char *want) {   /* want: a string of 14 characters, 'h' hidden or '.' shown */
    size_t i, n = strlen(want);
    for (i = 0; i < n; i++) if (ex_editor_line_hidden(e, i) != (want[i] == 'h')) {
        fprintf(stderr, "line %zu: hidden=%d, wanted %c\n", i, ex_editor_line_hidden(e, i), want[i]);
        return 0;
    }
    return 1;
}

static char *doc_text(ExDoc *d) { return ex_buffer_text(ex_doc_buffer(d), NULL); }

int main(int argc, char **argv) {
    ExRenderer *r;
    ExDoc *d;
    ExEditor *e;
    char *before, *after;
    size_t i;
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    SDL_SetHint(SDL_HINT_RENDER_DRIVER, "software");
    r = ex_renderer_create("folding", 800, 600);
    if (!r) { fprintf(stderr, "renderer: %s\n", ex_render_error()); return 1; }
    d = ex_doc_create(NOTE, strlen(NOTE));
    e = ex_editor_create(d);
    ex_editor_set_font(e, ex_font_builtin(ex_renderer_fonts(r), EX_FONT_UI_REGULAR), 16.0f, 150);
    ex_editor_set_viewport(e, 0, 0, 800, 600);
    before = doc_text(d);
    if (argc > 2 && strcmp(argv[1], "--ppm") == 0) {                    /* for looking at: the note drawn with some regions folded */
        ExTheme th;
        int w, h;
        uint8_t *px;
        FILE *f = fopen(argv[2], "wb");
        ex_theme_init_builtin(&th, EX_THEME_DARK);
        ex_editor_set_mode(e, EX_EDITOR_LIVE);
        ex_editor_toggle_fold_at_line(e, 2);
        ex_editor_toggle_fold_at_line(e, 8);
        ex_doc_set_caret(d, ex_buffer_line_start(ex_doc_buffer(d), 5));
        ex_renderer_clear(r, ex_theme_color(&th, EX_COLOR_BACKGROUND));
        ex_editor_draw(e, r, &th, 1, 1);
        px = ex_renderer_read_rgb(r, &w, &h);
        if (f && px) { fprintf(f, "P6\n%d %d\n255\n", w, h); fwrite(px, 1, (size_t)w * (size_t)h * 3, f); }
        if (f) fclose(f);
        free(px);
        return 0;
    }

    /* plain mode has no folding; source mode finds the six regions */
    CHECK(ex_editor_region_count(e) == 0);
    ex_editor_set_mode(e, EX_EDITOR_SOURCE);
    CHECK(ex_editor_region_count(e) == 6);
    CHECK(ex_editor_fold_count(e) == 0 && ex_editor_row_count(e) == 14);

    /* one region: the heading "Two" hides its two lines, and only those */
    CHECK(ex_editor_toggle_fold_at_line(e, 2) == 1);
    CHECK(hidden_set(e, "...hh........."));
    CHECK(ex_editor_row_count(e) == 12 && ex_editor_row_of_line(e, 5) == 3);
    CHECK(ex_editor_toggle_fold_at_line(e, 1) == 0);                    /* a line that is not a header */
    CHECK(ex_editor_toggle_fold_at_line(e, 2) == 1);
    CHECK(hidden_set(e, "..............") && ex_editor_fold_count(e) == 0);

    /* heading "One" hides everything up to "Four" including the nested headings */
    ex_editor_toggle_fold_at_line(e, 0);
    CHECK(hidden_set(e, ".hhhhhh.......") && ex_editor_row_count(e) == 8);
    ex_editor_fold(e, EX_FOLD_UNFOLD_ALL);
    CHECK(hidden_set(e, ".............."));

    /* list items: "item" hides its continuation and the nested item; "nested" only its own continuation */
    ex_editor_toggle_fold_at_line(e, 10);
    CHECK(hidden_set(e, "...........h.."));
    ex_editor_toggle_fold_at_line(e, 8);
    CHECK(hidden_set(e, ".........hhh.."));
    ex_editor_fold(e, EX_FOLD_UNFOLD_ALL);

    /* fold all, then less, level by level */
    ex_editor_fold(e, EX_FOLD_ALL);
    CHECK(hidden_set(e, ".hhhhhh.hhhhhh"));
    ex_editor_fold(e, EX_FOLD_LESS);                                    /* One and Four open; the deeper ones stay folded */
    CHECK(hidden_set(e, "...hh.h..hhh.."));
    ex_editor_fold(e, EX_FOLD_LESS);                                    /* Two, Three and item open; nested stays folded */
    CHECK(hidden_set(e, "...........h.."));
    ex_editor_fold(e, EX_FOLD_LESS);
    CHECK(hidden_set(e, ".............."));
    ex_editor_fold(e, EX_FOLD_LESS);                                    /* nothing folded: nothing happens */
    CHECK(ex_editor_fold_count(e) == 0);

    /* more: deepest level first */
    ex_editor_fold(e, EX_FOLD_MORE);
    CHECK(hidden_set(e, "...........h.."));
    ex_editor_fold(e, EX_FOLD_MORE);
    CHECK(hidden_set(e, "...hh.h..hhh.."));
    ex_editor_fold(e, EX_FOLD_MORE);
    CHECK(hidden_set(e, ".hhhhhh.hhhhhh"));
    ex_editor_fold(e, EX_FOLD_MORE);                                    /* everything is folded already */
    CHECK(hidden_set(e, ".hhhhhh.hhhhhh"));
    ex_editor_fold(e, EX_FOLD_UNFOLD_ALL);

    /* the setting switches: headings only, then lists only */
    ex_editor_set_folding(e, 1, 0);
    CHECK(ex_editor_region_count(e) == 4);
    ex_editor_set_folding(e, 0, 1);
    CHECK(ex_editor_region_count(e) == 2);
    ex_editor_fold(e, EX_FOLD_ALL);
    CHECK(hidden_set(e, ".........hhh.."));
    ex_editor_set_folding(e, 0, 0);
    CHECK(ex_editor_region_count(e) == 0 && hidden_set(e, ".............."));
    ex_editor_set_folding(e, 1, 1);
    CHECK(ex_editor_fold_count(e) == 0);                                /* turning a kind off forgot its folds */

    /* the caret skips hidden lines and a caret placed inside one opens the fold */
    ex_editor_toggle_fold_at_line(e, 2);
    ex_doc_set_caret(d, ex_buffer_line_start(ex_doc_buffer(d), 2) + 3);
    ex_editor_key(e, r, EX_KEY_DOWN, 0);
    CHECK(ex_buffer_line_of_offset(ex_doc_buffer(d), ex_doc_sel(d, 0).head) == 5);
    ex_editor_key(e, r, EX_KEY_UP, 0);
    CHECK(ex_buffer_line_of_offset(ex_doc_buffer(d), ex_doc_sel(d, 0).head) == 2);
    ex_doc_set_caret(d, ex_buffer_line_start(ex_doc_buffer(d), 2) + 6);       /* the end of the header */
    ex_editor_key(e, r, EX_KEY_RIGHT, 0);
    CHECK(ex_buffer_line_of_offset(ex_doc_buffer(d), ex_doc_sel(d, 0).head) == 5);
    ex_editor_key(e, r, EX_KEY_LEFT, 0);
    CHECK(ex_buffer_line_of_offset(ex_doc_buffer(d), ex_doc_sel(d, 0).head) == 2 && ex_editor_fold_count(e) == 1);
    ex_doc_set_caret(d, ex_buffer_line_start(ex_doc_buffer(d), 4));            /* put inside the hidden text: the fold opens */
    CHECK(ex_editor_line_hidden(e, 4) == 0 && ex_editor_fold_count(e) == 0);
    /* folding the line the caret is in (a body line) folds the region around it and moves the caret to the header */
    ex_editor_fold(e, EX_FOLD_TOGGLE_LINE);
    CHECK(hidden_set(e, "...hh........."));
    CHECK(ex_buffer_line_of_offset(ex_doc_buffer(d), ex_doc_sel(d, 0).head) == 2);
    ex_editor_fold(e, EX_FOLD_TOGGLE_LINE);                             /* on the header: opens again */
    CHECK(ex_editor_fold_count(e) == 0);

    /* folds follow the edits: text typed above moves them, a deleted header drops its fold */
    ex_editor_toggle_fold_at_line(e, 2);
    ex_doc_set_caret(d, 0);
    ex_doc_replace_selections(d, "new line\n", 9, 0);
    CHECK(hidden_set(e, "....hh........."));                            /* lines moved down by one */
    ex_doc_set_caret(d, ex_buffer_line_start(ex_doc_buffer(d), 0));
    {
        ExChange c;
        size_t a = ex_buffer_line_start(ex_doc_buffer(d), 3), b = ex_buffer_line_start(ex_doc_buffer(d), 4);   /* "## Two\n" */
        c.offset = a; c.remove_len = b - a; c.text = ""; c.text_len = 0;
        ex_doc_apply(d, &c, 1, 0, NULL, 0);
    }
    CHECK(ex_editor_fold_count(e) == 0 && hidden_set(e, ".............."));
    ex_doc_undo(d);
    ex_doc_undo(d);

    /* a long run of random folds and edits never leaves a caret in hidden text or changes text it was not asked to */
    after = doc_text(d);
    CHECK(strcmp(before, after) == 0);                                  /* undo got the text back: folding never touched it */
    free(after);
    srand(7);
    for (i = 0; i < 400; i++) {
        size_t lines;
        int op = rand() % 7;
        ExSel p;
        ex_editor_fold(e, op == 0 ? EX_FOLD_ALL : op == 1 ? EX_FOLD_MORE : op == 2 ? EX_FOLD_LESS : EX_FOLD_TOGGLE_LINE);
        lines = ex_buffer_line_count(ex_doc_buffer(d));
        if (op >= 3) ex_doc_set_caret(d, ex_buffer_line_start(ex_doc_buffer(d), (size_t)rand() % lines));
        if (op == 6) {
            static const char *ins[] = { "# H\n", "x\n", "- li\n  more\n", "\n" };
            const char *t = ins[rand() % 4];
            ex_doc_replace_selections(d, t, strlen(t), 0);
        }
        ex_editor_key(e, r, rand() % 2 ? EX_KEY_DOWN : EX_KEY_UP, 0);
        (void)ex_editor_row_count(e);
        p = ex_doc_sel(d, 0);
        CHECK(!ex_editor_line_hidden(e, ex_buffer_line_of_offset(ex_doc_buffer(d), p.head)));
        CHECK(ex_editor_row_count(e) >= 1 && ex_editor_row_count(e) <= ex_buffer_line_count(ex_doc_buffer(d)));
    }

    /* W9: the folds as header lines, for the session: read from one editor, applied to another made later for the same text */
    {
        ExDoc *d2 = ex_doc_create(NOTE, strlen(NOTE)), *d3 = ex_doc_create(NOTE, strlen(NOTE));
        ExEditor *e2 = ex_editor_create(d2), *e3 = ex_editor_create(d3);
        size_t got[8], want[3] = { 2, 8, 99 }, one[2] = { 1, 6 };
        long n;
        ex_editor_set_mode(e3, EX_EDITOR_LIVE);                             /* (e is full of the random edits above: a fresh editor on the same text) */
        n = ex_editor_folded_lines(e3, got, 8);
        CHECK(n == 0);                                                      /* nothing folded: nothing to save */
        ex_editor_toggle_fold_at_line(e3, 8);
        ex_editor_toggle_fold_at_line(e3, 2);
        n = ex_editor_folded_lines(e3, got, 8);
        CHECK(n == 2 && got[0] == 2 && got[1] == 8);                        /* header lines, ascending, whatever order they were folded in */
        CHECK(ex_editor_folded_lines(e3, got, 1) == 2 && got[0] == 2);      /* the count is the whole count, the array holds what fits */
        ex_editor_set_font(e2, ex_font_builtin(ex_renderer_fonts(r), EX_FONT_UI_REGULAR), 16.0f, 150);
        ex_editor_set_viewport(e2, 0, 0, 800, 600);
        CHECK(ex_editor_folded_lines(e2, got, 8) == -1);                    /* a plain editor does not fold: nothing is said, so the caller keeps what it had */
        ex_editor_set_mode(e2, EX_EDITOR_LIVE);
        CHECK(ex_editor_set_folded_lines(e2, want, 3) == 2);                /* line 99 is no region: ignored */
        CHECK(ex_editor_fold_count(e2) == 2 && ex_editor_line_hidden(e2, 3) && ex_editor_line_hidden(e2, 4) && !ex_editor_line_hidden(e2, 2));
        CHECK(ex_editor_line_hidden(e2, 9) && ex_editor_line_hidden(e2, 11) && !ex_editor_line_hidden(e2, 12));
        n = ex_editor_folded_lines(e2, got, 8);
        CHECK(n == 2 && got[0] == 2 && got[1] == 8);
        CHECK(ex_editor_set_folded_lines(e2, one, 2) == 0);                 /* line 1 is a paragraph, 6 a body line: only a header counts, and the earlier folds are replaced, not added to */
        CHECK(ex_editor_fold_count(e2) == 0 && !ex_editor_line_hidden(e2, 3));
        CHECK(ex_editor_set_folded_lines(e2, NULL, 0) == 0 && ex_editor_fold_count(e2) == 0 && !ex_editor_line_hidden(e2, 3));
        /* a caret inside a region that is folded opens it, as typing there always does */
        ex_editor_set_folded_lines(e2, want, 2);
        ex_doc_set_caret(d2, ex_buffer_line_start(ex_doc_buffer(d2), 3));
        CHECK(ex_editor_line_hidden(e2, 3) == 0 && ex_editor_fold_count(e2) == 1);
        /* the header lines follow the edits: a line added above moves them down by one */
        ex_editor_set_folded_lines(e2, want, 2);
        ex_doc_set_caret(d2, 0);
        ex_doc_replace_selections(d2, "new\n", 4, 0);
        n = ex_editor_folded_lines(e2, got, 8);
        CHECK(n == 2 && got[0] == 3 && got[1] == 9);
        /* folding off in the settings: the editor says it cannot fold, so what the tab saved stays */
        ex_editor_set_folding(e2, 0, 0);
        CHECK(ex_editor_folded_lines(e2, got, 8) == -1);
        ex_editor_set_folding(e2, 1, 0);                                    /* headings only: the list item is not a region any more */
        CHECK(ex_editor_set_folded_lines(e2, want, 2) == 1 && ex_editor_folded_lines(e2, got, 8) == 1);
        {   /* ISSUES 120 (e): the folds also know their header's text, so a heading that moved (lines added above it outside Exhaust) is folded again */
            ExDoc *d4 = ex_doc_create(NOTE, strlen(NOTE)), *d5;
            ExEditor *e4 = ex_editor_create(d4), *e5;
            size_t hdr[2] = { 2, 8 }, at[2];
            uint32_t keys[2], k2[2];
            char *moved = malloc(strlen(NOTE) + 32);
            ex_editor_set_mode(e4, EX_EDITOR_LIVE);
            ex_editor_line_keys(e4, hdr, keys, 2);
            CHECK(keys[0] && keys[1] && keys[0] != keys[1]);
            { size_t past = 999; uint32_t z = 1; ex_editor_line_keys(e4, &past, &z, 1); CHECK(z == 0); }
            sprintf(moved, "one\ntwo\nthree\n%s", NOTE);                       /* three lines more above everything */
            d5 = ex_doc_create(moved, strlen(moved));
            e5 = ex_editor_create(d5);
            ex_editor_set_mode(e5, EX_EDITOR_LIVE);
            CHECK(ex_editor_set_folded_lines_keyed(e5, hdr, keys, 2) == 2);
            CHECK(ex_editor_folded_lines(e5, at, 2) == 2 && at[0] == 5 && at[1] == 11);
            ex_editor_line_keys(e5, at, k2, 2);
            CHECK(k2[0] == keys[0] && k2[1] == keys[1]);
            CHECK(ex_editor_set_folded_lines(e5, hdr, 2) == 0 || ex_editor_folded_lines(e5, at, 2) != 2 || at[0] != 5);   /* by number alone they are lost */
            k2[0] = 12345; k2[1] = keys[1];                                         /* a key no header has: the line, as before */
            CHECK(ex_editor_set_folded_lines_keyed(e4, hdr, k2, 2) == 2 && ex_editor_folded_lines(e4, at, 2) == 2 && at[0] == 2 && at[1] == 8);
            CHECK(ex_editor_set_folded_lines_keyed(e4, hdr, NULL, 2) == 2);         /* no keys: the numbers */
            free(moved);
            ex_editor_free(e4); ex_editor_free(e5);
            ex_doc_free(d4); ex_doc_free(d5);
        }
        ex_editor_free(e2); ex_editor_free(e3);
        ex_doc_free(d2); ex_doc_free(d3);
    }

    /* ISSUES 89: an open heading's fold marker shows on the caret's line and, since 2026-12-11, on the line under the pointer */
    {
        ExTheme th;
        ExDoc *dh = ex_doc_create(NOTE, strlen(NOTE));
        ExEditor *eh = ex_editor_create(dh);
        float cx, cy, cw, ch;
        int w, h, x, y;
        uint8_t *a, *b;
        size_t diff = 0;
        ex_theme_init_builtin(&th, EX_THEME_DARK);
        ex_editor_set_font(eh, ex_font_builtin(ex_renderer_fonts(r), EX_FONT_UI_REGULAR), 16.0f, 150);
        ex_editor_set_viewport(eh, 0, 0, 800, 600);
        ex_editor_set_mode(eh, EX_EDITOR_LIVE);
        ex_doc_set_caret(dh, ex_buffer_line_start(ex_doc_buffer(dh), 3));   /* "## Two": where its row is */
        ex_renderer_clear(r, ex_theme_color(&th, EX_COLOR_BACKGROUND));
        ex_editor_draw(eh, r, &th, 1, 1);
        ex_doc_set_caret(dh, ex_buffer_line_start(ex_doc_buffer(dh), 2));
        ex_editor_caret_rect(eh, r, &cx, &cy, &cw, &ch);
        ex_doc_set_caret(dh, ex_buffer_line_start(ex_doc_buffer(dh), 3));    /* the caret on "a": no marker of its own */
        ex_renderer_clear(r, ex_theme_color(&th, EX_COLOR_BACKGROUND));
        ex_editor_draw(eh, r, &th, 1, 0);
        a = ex_renderer_read_rgb(r, &w, &h);
        ex_editor_pointer_moved(eh, 400.0f, cy + ch / 2.0f, 1);              /* the pointer over the heading line */
        ex_renderer_clear(r, ex_theme_color(&th, EX_COLOR_BACKGROUND));
        ex_editor_draw(eh, r, &th, 1, 0);
        b = ex_renderer_read_rgb(r, &w, &h);
        for (y = (int)cy; a && b && y < (int)(cy + ch) && y < h; y++) for (x = 0; x < 14; x++) if (memcmp(a + ((size_t)y * (size_t)w + (size_t)x) * 3, b + ((size_t)y * (size_t)w + (size_t)x) * 3, 3)) diff++;
        CHECK(diff > 10);                                                    /* the triangle in the gutter */
        free(a); free(b);
        ex_editor_free(eh); ex_doc_free(dh); ex_theme_free(&th);
    }

    free(before);
    ex_editor_free(e);
    ex_doc_free(d);
    ex_renderer_destroy(r);
    printf("%s\n", failures ? "FAIL" : "ok");
    return failures ? 1 : 0;
}
