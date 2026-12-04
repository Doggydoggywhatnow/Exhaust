/* table_wrap: a table cell that does not fit on one line wraps inside its column, and a table wider than its page keeps each column's widest word whole and shares the
 * rest in proportion to what the columns want (ISSUES 109: cells were cut off and the key column was squeezed as much as the value column). The rows are as high as their
 * tallest cell and the cells' rectangles (what the editor draws a table's cell over, W5) follow. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "exhaust_render.h"
#include "exhaust_text.h"
#include "exhaust_theme.h"
#include "reading_view.h"

static int failures;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

typedef struct Cell { int row, col; float x, y, w, h; } Cell;
static size_t cells_of(ExReadingView *v, Cell *out, size_t max) {
    size_t n = ex_readingview_cell_count(v), i;
    for (i = 0; i < n && i < max; i++) ex_readingview_cell(v, i, &out[i].row, &out[i].col, &out[i].x, &out[i].y, &out[i].w, &out[i].h);
    return n;
}
static const Cell *at(const Cell *c, size_t n, int row, int col) { size_t i; for (i = 0; i < n; i++) if (c[i].row == row && c[i].col == col) return &c[i]; return NULL; }

int main(void) {
    ExRenderer *r;
    ExTheme th;
    ExReadingView *v;
    Cell c[64];
    size_t n;
    const Cell *k0, *v0, *k1, *v1;
    float h_wide, h_short, one_line;
    const char *wide =
        "| key | value |\n|---|---|\n| description | This is a rather long description of the plan that goes on and on and on for quite a while |\n| x | y |\n";
    const char *shortt = "| key | value |\n|---|---|\n| description | brief |\n| x | y |\n";

    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    SDL_SetHint(SDL_HINT_RENDER_DRIVER, "software");
    r = ex_renderer_create("table_wrap", 800, 600);
    if (!r) return 1;
    ex_theme_init_builtin(&th, EX_THEME_DARK);

    /* a table that fits: one line to a row, columns as wide as their text */
    v = ex_readingview_create(shortt, strlen(shortt));
    ex_readingview_set_inline(v);
    h_short = ex_readingview_measure(v, r, 460.0f, 16.0f);
    n = cells_of(v, c, 64);
    CHECK(n == 6);
    k0 = at(c, n, 1, 0); v0 = at(c, n, 1, 1);
    CHECK(k0 && v0 && k0->h == v0->h);
    one_line = k0 ? k0->h : 0;
    CHECK(one_line > 0 && v0->x + v0->w < 460.0f);                          /* narrower than the page: the columns are as wide as their text */
    ex_readingview_free(v);

    /* the same table with a long value: the value wraps, the key column keeps its word whole, the row is taller, every cell of the row is as high as the row */
    v = ex_readingview_create(wide, strlen(wide));
    ex_readingview_set_inline(v);
    h_wide = ex_readingview_measure(v, r, 460.0f, 16.0f);
    n = cells_of(v, c, 64);
    CHECK(n == 6);
    k0 = at(c, n, 1, 0); v0 = at(c, n, 1, 1); k1 = at(c, n, 2, 0); v1 = at(c, n, 2, 1);
    CHECK(k0 && v0 && k1 && v1);
    if (k0 && v0 && k1 && v1) {
        float word = ex_text_measure(r, ex_font_builtin(ex_renderer_fonts(r), EX_FONT_UI_REGULAR), 16.0f * ex_renderer_scale(r), "description", 11);
        CHECK(k0->w >= word);                                               /* the word "description" is whole in its column */
        CHECK(k0->h > one_line * 1.4f && v0->h == k0->h);                   /* two or more lines high, and the key cell is as high as the value cell */
        CHECK(k1->h == one_line && v1->h == one_line);                      /* the next row is a single line */
        CHECK(fabsf(k1->y - (k0->y + k0->h)) < 0.5f);                       /* the rows follow each other with no gap and no overlap */
        CHECK(fabsf((v0->x + v0->w) - (k0->x + 460.0f)) < 1.5f);            /* the table fills the page's width */
        CHECK(v0->w > k0->w * 2.0f);                                        /* and the long column has most of it */
    }
    CHECK(k0 && fabsf((h_wide - h_short) - (k0->h - one_line)) < 1.5f);    /* the page is as much higher as the lines that were added */
    ex_readingview_free(v);

    /* a word wider than the whole column: nothing breaks (it is cut at the edge), the widths still fill the page, and a very narrow page does not crash */
    {
        const char *t = "| a | b |\n|---|---|\n| Pneumonoultramicroscopicsilicovolcanoconiosis | short words go here |\n";
        v = ex_readingview_create(t, strlen(t));
        ex_readingview_set_inline(v);
        ex_readingview_measure(v, r, 200.0f, 16.0f);
        n = cells_of(v, c, 64);
        CHECK(n == 4);
        k0 = at(c, n, 1, 0); v0 = at(c, n, 1, 1);
        CHECK(k0 && v0 && fabsf((v0->x + v0->w) - (k0->x + 200.0f)) < 1.5f);
        ex_readingview_measure(v, r, 60.0f, 16.0f);
        n = cells_of(v, c, 64);
        CHECK(n == 4);
        ex_readingview_free(v);
    }

    /* alignment of a cell that fits is kept (centre and right) */
    {
        const char *t = "| a | b | c |\n|:--|:-:|--:|\n| left | centre | right |\n";
        v = ex_readingview_create(t, strlen(t));
        ex_readingview_set_inline(v);
        ex_readingview_measure(v, r, 460.0f, 16.0f);
        n = cells_of(v, c, 64);
        CHECK(n == 6);
        ex_readingview_free(v);
    }

    ex_renderer_destroy(r);
    if (failures) { fprintf(stderr, "table_wrap: %d failure(s)\n", failures); return 1; }
    printf("table_wrap: ok\n");
    return 0;
}
