/* find_reading (W9): find in a page in reading mode. The text searched is the text the page draws, in reading order, without the marks of the source and without
 * the text of a shut callout; every match is drawn behind its text (the current one in the selection color); next and previous wrap and scroll only when the match is
 * not on screen; a new text or width keeps the current match; the find bar works on a reading widget with no replace row and goes back to the editor with it.
 * Also the callouts' fold state the reader toggled: kept by key when the text changes, written and read as the session does. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "exhaust_find.h"
#include "exhaust_findbar.h"
#include "exhaust_render.h"
#include "exhaust_theme.h"
#include "exhaust_ui.h"
#include "reading_view.h"

static int failures;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

static ExRenderer *g_r;
static ExTheme g_theme;

static const char *NOTE =
    "# Title\n\n"
    "The quick brown fox jumps over the lazy dog. The fox is quick.\n\n"
    "> [!note]- Closed callout\n> hidden fox inside\n\n"
    "> [!tip] Open callout\n> visible fox here\n\n"
    "| a | b |\n| --- | --- |\n| fox | ab |\n| cd | ef |\n\n"
    "- list fox item\n\n"
    "```\ncode fox\nsecond line\n```\n";

static ExFind *compile(const char *pat, int regex, int match_case, int word) {
    ExFindOptions o;
    char err[160];
    o.regex = regex; o.match_case = match_case; o.whole_word = word;
    return ex_find_compile(pat, strlen(pat), &o, err, sizeof err);
}

static ExReadingView *make(const char *md, float w, float h) {
    ExReadingView *v = ex_readingview_create(md, strlen(md));
    ex_readingview_set_viewport(v, 0, 0, w, h);
    ex_renderer_clear(g_r, ex_theme_color(&g_theme, EX_COLOR_BACKGROUND));
    ex_readingview_draw(v, g_r, &g_theme, 16.0f);
    return v;
}

static void redraw(ExReadingView *v) {
    ex_renderer_clear(g_r, ex_theme_color(&g_theme, EX_COLOR_BACKGROUND));
    ex_readingview_draw(v, g_r, &g_theme, 16.0f);
}

static int click_first(ExReadingView *v, float w, float h) {
    float x, y;
    for (y = 4; y < h; y += 6)
        for (x = 4; x < w; x += 6)
            if (ex_readingview_mouse(v, EX_MOUSE_DOWN, x, y)) { ex_readingview_mouse(v, EX_MOUSE_UP, x, y); return 1; }
    return 0;
}

static uint32_t pixel(const uint8_t *px, int w, int x, int y) { const uint8_t *p = px + ((size_t)y * (size_t)w + (size_t)x) * 3; return (uint32_t)p[0] << 16 | (uint32_t)p[1] << 8 | p[2]; }

/* The color a match's band has at its top left corner (above the glyphs): the highlight, the selection color, or the background. */
static uint32_t band_color(ExReadingView *v, size_t i) {
    float x, y, w, h;
    int W, H;
    uint32_t c = 0;
    uint8_t *px;
    if (!ex_readingview_find_rect(v, g_r, i, &x, &y, &w, &h)) return 0xdeadbe;
    px = ex_renderer_read_rgb(g_r, &W, &H);
    if (px && x >= 0 && y >= 0 && (int)(y + h) - 2 < H && (int)x + 1 < W) c = pixel(px, W, (int)x + 1, (int)(y + h) - 2);     /* the bottom left of the band: under the letters */
    free(px);
    return c;
}

static uint32_t corner_color(void) {
    int W, H;
    uint32_t c;
    uint8_t *px = ex_renderer_read_rgb(g_r, &W, &H);
    c = px ? pixel(px, W, 2, 2) : 0;
    free(px);
    return c;
}

static void test_text_and_matches(void) {
    ExReadingView *v = make(NOTE, 600, 700);
    ExFind *f = compile("fox", 0, 0, 0);
    const char *t;
    size_t n;
    CHECK(f != NULL);
    CHECK(ex_readingview_find_count(v) == 0 && ex_readingview_find_current(v) == 0);          /* no find: nothing kept */
    CHECK(ex_readingview_find_text(v, &n)[0] == 0 && n == 0);
    ex_readingview_set_find(v, f);
    t = ex_readingview_find_text(v, &n);
    CHECK(n > 40 && strstr(t, "The quick brown fox jumps over the lazy dog. The fox is quick.") != NULL);
    CHECK(strstr(t, "Title") != NULL);
    CHECK(strstr(t, "hidden") == NULL);                                                      /* a shut callout is not drawn, so not searched */
    CHECK(strstr(t, "Closed callout") != NULL);                                              /* its title is */
    CHECK(strstr(t, "visible fox here") != NULL);
    CHECK(strstr(t, "[!") == NULL && strstr(t, "**") == NULL && strstr(t, "```") == NULL && strstr(t, "| ---") == NULL);   /* no marks of the source */
    CHECK(strstr(t, "foxab") == NULL && strstr(t, "fox ab") != NULL);                        /* the cells of a row are apart */
    CHECK(strstr(t, "ab\ncd") != NULL);                                                      /* the rows of a table are lines */
    CHECK(strstr(t, "code fox\nsecond line") != NULL);                                       /* so are the lines of a code block */
    CHECK(strstr(t, "fox.\nThe") == NULL);                                                   /* (a paragraph's own rows are joined by a space, not a line break) */
    CHECK(ex_readingview_find_count(v) == 6);                                                /* 2 + open callout + table + list + code; not the shut callout's */
    CHECK(ex_readingview_find_current(v) == 1);                                              /* the first at or below the top of the page */
    redraw(v);
    CHECK(ex_readingview_find_count(v) == 6);

    /* the highlights: the current match in the selection color, the others in the highlight color, the margin untouched */
    {
        uint32_t bg = corner_color(), cur = band_color(v, 0), other = band_color(v, 1);
        CHECK(cur != bg && other != bg && cur != other);
        ex_readingview_find_step(v, 1);
        CHECK(ex_readingview_find_current(v) == 2);
        redraw(v);
        CHECK(band_color(v, 1) == cur);                                                        /* the same two paragraph bands, the colors swapped with the current match */
        CHECK(band_color(v, 0) == other);
    }

    /* next and previous wrap */
    {
        size_t i;
        for (i = 0; i < 4; i++) ex_readingview_find_step(v, 1);
        CHECK(ex_readingview_find_current(v) == 6);
        ex_readingview_find_step(v, 1);
        CHECK(ex_readingview_find_current(v) == 1);
        ex_readingview_find_step(v, -1);
        CHECK(ex_readingview_find_current(v) == 6);
    }

    /* opening the shut callout lays the page out again and its text is searched: 7 matches */
    ex_readingview_set_find(v, f);
    CHECK(click_first(v, 600, 700));
    redraw(v);
    t = ex_readingview_find_text(v, &n);
    CHECK(strstr(t, "hidden fox inside") != NULL);
    CHECK(ex_readingview_find_count(v) == 7);

    /* no find: no highlight, no text, no matches */
    ex_readingview_set_find(v, NULL);
    CHECK(ex_readingview_find_count(v) == 0 && ex_readingview_find_current(v) == 0 && ex_readingview_find_text(v, &n)[0] == 0);
    ex_find_free(f);
    redraw(v);
    CHECK(band_color(v, 0) == 0xdeadbe);
    ex_readingview_free(v);
}

static void test_options(void) {
    ExReadingView *v = make(NOTE, 600, 700);
    ExFind *f = compile("FOX", 0, 1, 0);                                                      /* match case: none */
    ex_readingview_set_find(v, f);
    CHECK(ex_readingview_find_count(v) == 0 && ex_readingview_find_current(v) == 0);
    ex_readingview_set_find(v, NULL); ex_find_free(f);
    f = compile("QUICK", 0, 0, 0);
    ex_readingview_set_find(v, f);
    CHECK(ex_readingview_find_count(v) == 2);
    ex_readingview_set_find(v, NULL); ex_find_free(f);
    f = compile("o", 0, 0, 1);                                                                /* whole word: no word is just "o" */
    ex_readingview_set_find(v, f);
    CHECK(ex_readingview_find_count(v) == 0);
    ex_readingview_set_find(v, NULL); ex_find_free(f);
    f = compile("f(o)x\\b", 1, 0, 0);                                                         /* a regular expression */
    ex_readingview_set_find(v, f);
    CHECK(ex_readingview_find_count(v) == 6);
    ex_readingview_set_find(v, NULL); ex_find_free(f);
    f = compile("(a+)+$", 1, 0, 0);                                                           /* a pattern that cannot finish on a long text says so */
    {
        char big[4000];
        ExReadingView *w;
        memset(big, 'a', sizeof big - 3); big[sizeof big - 3] = 'b'; big[sizeof big - 2] = 0;
        w = make(big, 600, 400);
        ex_readingview_set_find(w, f);
        CHECK(ex_readingview_find_failed(w) || ex_readingview_find_count(w) == 0);
        ex_readingview_set_find(w, NULL);
        ex_readingview_free(w);
    }
    ex_find_free(f);
    ex_readingview_free(v);
}

static void test_wrapped_rows(void) {
    ExReadingView *v = make("alpha beta gamma delta epsilon zeta eta theta iota kappa lambda mu nu xi omicron pi rho sigma tau upsilon phi chi psi omega\n\nneedle in a haystack\n", 260, 500);
    ExFind *f = compile("sigma tau upsilon phi", 0, 0, 0), *g = compile("omega needle", 0, 0, 0);
    ex_readingview_set_find(v, f);
    CHECK(ex_readingview_find_count(v) == 1);                                                 /* across the end of a row: the row break is a space */
    ex_readingview_set_find(v, NULL);
    ex_readingview_set_find(v, g);
    CHECK(ex_readingview_find_count(v) == 0);                                                 /* but not across two paragraphs */
    ex_readingview_set_find(v, NULL);
    ex_find_free(f); ex_find_free(g);
    f = compile("phi chi", 0, 0, 0);
    ex_readingview_set_find(v, f);
    CHECK(ex_readingview_find_count(v) == 1);
    {                                                                                          /* the band is drawn on both rows when a match is split by a wrap: here, at least on one */
        float x, y, w, h;
        CHECK(ex_readingview_find_rect(v, g_r, 0, &x, &y, &w, &h) && w > 4 && h > 8);
    }
    ex_readingview_set_find(v, NULL);
    ex_find_free(f);
    ex_readingview_free(v);
}

static void test_scrolling(void) {
    char text[20000];
    size_t i, len = 0;
    ExReadingView *v;
    ExFind *f;
    float y0, sc;
    for (i = 0; i < 120; i++) len += (size_t)snprintf(text + len, sizeof text - len, "%sparagraph %zu\n\n", i == 2 || i == 3 || i == 100 ? "needle " : "", i);
    v = make(text, 600, 400);
    f = compile("needle", 0, 0, 0);
    ex_readingview_set_find(v, f);
    CHECK(ex_readingview_find_count(v) == 3 && ex_readingview_find_current(v) == 1);
    CHECK(ex_readingview_scroll_y(v) == 0);                                                   /* the first match is in view: no scroll */
    ex_readingview_find_step(v, 1);
    CHECK(ex_readingview_find_current(v) == 2 && ex_readingview_scroll_y(v) == 0);            /* the second too */
    ex_readingview_find_step(v, 1);
    CHECK(ex_readingview_find_current(v) == 3);
    sc = ex_readingview_scroll_y(v);
    CHECK(sc > 1000.0f);                                                                       /* far down: the page scrolled to it */
    redraw(v);
    {
        float x, y, w, h;
        CHECK(ex_readingview_find_rect(v, g_r, 2, &x, &y, &w, &h));
        CHECK(y >= 0 && y + h <= 400);                                                         /* and the match is on screen... */
        CHECK(y > 60 && y < 220);                                                              /* ...about a third of the way down */
    }
    ex_readingview_find_step(v, 1);                                                            /* wraps to the first: back at the top */
    CHECK(ex_readingview_find_current(v) == 1 && ex_readingview_scroll_y(v) == 0);
    ex_readingview_find_step(v, -1);
    CHECK(ex_readingview_find_current(v) == 3 && ex_readingview_scroll_y(v) > 1000.0f);
    ex_readingview_set_find(v, NULL);
    ex_find_free(f);

    /* a new pattern goes to the first match at or below the top of the page */
    ex_readingview_set_scroll(v, 600.0f);
    redraw(v);
    f = compile("needle", 0, 0, 0);
    y0 = ex_readingview_scroll_y(v);
    ex_readingview_set_find(v, f);
    CHECK(ex_readingview_find_current(v) == 3);                                               /* 2 and 3 are above the top: the one at paragraph 100 */
    CHECK(ex_readingview_find_count(v) == 3);
    (void)y0;
    ex_readingview_set_find(v, NULL);
    ex_find_free(f);
    ex_readingview_free(v);
}

static void test_layout_keeps_current(void) {
    char text[6000];
    size_t i, len = 0;
    ExReadingView *v;
    ExFind *f;
    for (i = 0; i < 30; i++) len += (size_t)snprintf(text + len, sizeof text - len, "item %zu has a mark in it\n\n", i);
    v = make(text, 600, 300);
    f = compile("mark", 0, 0, 0);
    ex_readingview_set_find(v, f);
    CHECK(ex_readingview_find_count(v) == 30);
    ex_readingview_find_step(v, 1); ex_readingview_find_step(v, 1);
    CHECK(ex_readingview_find_current(v) == 3);
    ex_readingview_set_viewport(v, 0, 0, 420, 300);                                           /* the width changes: laid out again, the same text */
    redraw(v);
    CHECK(ex_readingview_find_count(v) == 30 && ex_readingview_find_current(v) == 3);
    {                                                                                          /* the text changes elsewhere (another pane edits it): the same number */
        char more[8000];
        snprintf(more, sizeof more, "%sa last paragraph\n", text);
        ex_readingview_set_text(v, more, strlen(more));
        redraw(v);
        CHECK(ex_readingview_find_count(v) == 30 && ex_readingview_find_current(v) == 3);
        snprintf(more, sizeof more, "A long new first paragraph of text without the word, more than the gap between two items.\n\n%s", text);
        ex_readingview_set_text(v, more, strlen(more));                                       /* everything moves down in the text, as many matches as before: still the third */
        redraw(v);
        CHECK(ex_readingview_find_count(v) == 30 && ex_readingview_find_current(v) == 3);
        snprintf(more, sizeof more, "a new first mark\n\n%s", text);                          /* a match added before it: the count grows, the current one stays near */
        ex_readingview_set_text(v, more, strlen(more));
        redraw(v);
        CHECK(ex_readingview_find_count(v) == 31 && ex_readingview_find_current(v) >= 1);
    }
    ex_readingview_set_find(v, NULL);
    ex_find_free(f);
    ex_readingview_free(v);
}

/* ---- the find bar on a reading widget ---- */

static void test_findbar_reading(void) {
    ExUi *ui = ex_ui_create(g_r, &g_theme, 16.0f);
    ExWidget *root = ex_widget_box(ui, 1, "root"), *rw, *ew;
    ExDoc *d = ex_doc_create("one fox\ntwo foxes\n", 17);
    ExFindBar *fb = ex_findbar_create(ui);
    rw = ex_widget_reading(ui, NOTE, strlen(NOTE), "page");
    ew = ex_widget_editor(ui, d, "note");
    ex_editor_set_mode(ew->editor, EX_EDITOR_SOURCE);
    root->width = ex_size_grow(); root->height = ex_size_grow();
    rw->width = ex_size_grow(); rw->height = ex_size_grow();
    ew->width = ex_size_grow(); ew->height = ex_size_grow();
    ex_widget_add(root, rw);
    ex_ui_layout(ui, root, 600, 700);
    ex_ui_draw(ui, root, 1);

    ex_findbar_open(fb, rw, 1);                                                                /* opened for replacing: a page has no replace row */
    CHECK(ex_findbar_is_open(fb) && !ex_findbar_widget(fb)->hidden);
    CHECK(ex_findbar_widget(fb)->first_child->next->hidden);
    ex_findbar_set_pattern(fb, "fox");
    ex_findbar_update(fb);
    CHECK(ex_findbar_match_count(fb) == 6);
    CHECK(strcmp(ex_findbar_status(fb), "1 of 6") == 0);
    ex_findbar_next(fb, 1);
    CHECK(strcmp(ex_findbar_status(fb), "2 of 6") == 0);
    ex_findbar_next(fb, -1); ex_findbar_next(fb, -1);
    CHECK(strcmp(ex_findbar_status(fb), "6 of 6") == 0);                                       /* wraps backwards */
    ex_findbar_set_option(fb, EX_FINDBAR_CASE, 1);
    ex_findbar_set_pattern(fb, "Fox");
    ex_findbar_update(fb);
    CHECK(ex_findbar_match_count(fb) == 0 && strcmp(ex_findbar_status(fb), "No results") == 0);
    ex_findbar_set_option(fb, EX_FINDBAR_CASE, 0);
    ex_findbar_set_pattern(fb, "(unclosed");
    ex_findbar_set_option(fb, EX_FINDBAR_REGEX, 1);
    ex_findbar_update(fb);
    CHECK(ex_findbar_match_count(fb) == 0 && strcmp(ex_findbar_status(fb), "No results") != 0);   /* the pattern's error */
    ex_findbar_set_option(fb, EX_FINDBAR_REGEX, 0);
    ex_findbar_set_pattern(fb, "fox");
    ex_findbar_update(fb);
    CHECK(ex_findbar_match_count(fb) == 6);
    CHECK(ex_findbar_replace(fb) == 0 && ex_findbar_replace_all(fb) == 0);                     /* nothing to replace in a page */

    /* the text of the page changes (another pane edits the note): the count follows on the next update */
    {
        char more[2000];
        snprintf(more, sizeof more, "%s\nand one more fox here\n", NOTE);
        ex_reading_set_text(rw, more, strlen(more));
        ex_ui_layout(ui, root, 600, 700);
        ex_ui_draw(ui, root, 1);
        ex_findbar_update(fb);
        CHECK(ex_findbar_match_count(fb) == 7);
    }

    /* the bar follows the active tab: now an editor, and with the replace row (it was opened for replacing) */
    ex_widget_remove(root, rw);
    ex_findbar_target_closed(fb, rw);
    ex_widget_free(rw);
    ex_widget_add(root, ew);
    ex_findbar_set_target(fb, ew);
    ex_findbar_update(fb);
    CHECK(ex_findbar_match_count(fb) == 2);
    CHECK(!ex_findbar_widget(fb)->first_child->next->hidden);

    /* and back to a page: no replace row again */
    ex_widget_remove(root, ew);
    rw = ex_widget_reading(ui, NOTE, strlen(NOTE), "page");
    rw->width = ex_size_grow(); rw->height = ex_size_grow();
    ex_widget_add(root, rw);
    ex_findbar_set_target(fb, rw);
    ex_ui_layout(ui, root, 600, 700);
    ex_ui_draw(ui, root, 1);
    ex_findbar_update(fb);
    CHECK(ex_findbar_widget(fb)->first_child->next->hidden);
    CHECK(ex_findbar_match_count(fb) == 6);

    /* closing the page while the bar is open: it forgets it without touching it */
    ex_findbar_target_closed(fb, rw);
    ex_widget_remove(root, rw);
    ex_widget_free(rw);
    ex_findbar_update(fb);
    CHECK(ex_findbar_match_count(fb) == 0);
    ex_findbar_close(fb);
    ex_findbar_free(fb);
    ex_widget_free(ew);
    ex_widget_free(root);
    ex_doc_free(d);
    ex_ui_free(ui);
}

/* ---- the callouts' fold state ---- */

static const char *CALLOUTS =
    "# Notes\n\n"
    "> [!note]- Shut by its marker\n> body one\n\n"
    "> [!tip]+ Open by its marker\n> body two\n\n"
    "> [!note]- Shut by its marker\n> body three\n\n"
    "> [!warning]- Another\n> body four\n";

static int shown(ExReadingView *v, const char *needle) {
    ExFind *f = compile(needle, 0, 0, 0);
    int r;
    ex_readingview_set_find(v, f);
    r = (int)ex_readingview_find_count(v);
    ex_readingview_set_find(v, NULL);
    ex_find_free(f);
    return r;
}

static void test_callout_state(void) {
    ExReadingView *v = make(CALLOUTS, 600, 700), *w;
    char *st, *st2;
    CHECK(shown(v, "body one") == 0 && shown(v, "body two") == 1 && shown(v, "body three") == 0 && shown(v, "body four") == 0);   /* the markers */
    st = ex_readingview_callout_state(v);
    CHECK(st && st[0] == 0);                                                                   /* nothing toggled: nothing kept */
    free(st);

    CHECK(click_first(v, 600, 700));                                                           /* the first title: opens "Shut by its marker" (the first of two) */
    redraw(v);
    CHECK(shown(v, "body one") == 1 && shown(v, "body three") == 0);
    st = ex_readingview_callout_state(v);
    CHECK(st && strlen(st) == 17 && st[0] == 'o');                                             /* kept, as one word: open and 16 hexadecimal digits */
    {
        size_t i;
        for (i = 1; st && i < 17; i++) CHECK((st[i] >= '0' && st[i] <= '9') || (st[i] >= 'a' && st[i] <= 'f'));
    }

    /* the text changes (the note is edited in another pane): the state stays, by key */
    {
        char more[3000];
        snprintf(more, sizeof more, "A new first paragraph.\n\n> [!info]- Brand new\n> body zero\n\n%s", CALLOUTS);
        ex_readingview_set_text(v, more, strlen(more));
        redraw(v);
        CHECK(shown(v, "body one") == 1);                                                      /* still the one that was opened, whatever its number is now */
        CHECK(shown(v, "body three") == 0 && shown(v, "body zero") == 0);                      /* the others went with their markers */
    }
    st2 = ex_readingview_callout_state(v);
    CHECK(st2 && strcmp(st, st2) == 0);
    free(st2);

    /* a new view for the same note (the tab was closed and reopened) is given the state as the session wrote it */
    w = make(CALLOUTS, 600, 700);
    CHECK(shown(w, "body one") == 0);
    ex_readingview_set_callout_state(w, st);
    redraw(w);
    CHECK(shown(w, "body one") == 1 && shown(w, "body three") == 0 && shown(w, "body two") == 1);
    ex_readingview_free(w);

    free(st);

    /* a callout put back to what its marker says is forgotten */
    w = make(CALLOUTS, 600, 700);
    CHECK(click_first(w, 600, 700));
    redraw(w);
    st2 = ex_readingview_callout_state(w);
    CHECK(st2 && strlen(st2) == 17);
    free(st2);
    CHECK(click_first(w, 600, 700));
    redraw(w);
    st2 = ex_readingview_callout_state(w);
    CHECK(st2 && st2[0] == 0);
    free(st2);
    ex_readingview_free(w);

    /* a damaged list: words that are not a state are skipped; only good ones are applied and written back */
    w = make(CALLOUTS, 600, 700);
    ex_readingview_set_callout_state(w, "x garbage o12 oZZZZZZZZZZZZZZZZ  c0123456789abcdef  o");
    st = ex_readingview_callout_state(w);
    CHECK(st && strcmp(st, "c0123456789abcdef") == 0);
    free(st);
    ex_readingview_set_callout_state(w, NULL);
    st = ex_readingview_callout_state(w);
    CHECK(st && st[0] == 0);
    free(st);
    ex_readingview_free(w);
    ex_readingview_free(v);
}

int main(void) {
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    SDL_SetHint(SDL_HINT_RENDER_DRIVER, "software");
    g_r = ex_renderer_create("find_reading", 640, 720);
    if (!g_r) { fprintf(stderr, "renderer: %s\n", ex_render_error()); return 1; }
    ex_theme_init_builtin(&g_theme, EX_THEME_DARK);
    test_text_and_matches();
    test_options();
    test_wrapped_rows();
    test_scrolling();
    test_layout_keeps_current();
    test_findbar_reading();
    test_callout_state();
    ex_renderer_destroy(g_r);
    printf("%s\n", failures ? "FAIL" : "ok");
    return failures ? 1 : 0;
}
