/* sidebar_handle: the handle of a hidden sidebar (a strip at the window's edge to pull it back with) looks like the divider between a shown sidebar and the text, and like
 * the dividers that are all that is left of a main text view squeezed away: a thin line in the colour of borders in the middle of a narrow strip, not a solid bar. The line takes
 * the accent colour while the handle is being dragged, as the divider's does. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "exhaust_panes.h"
#include "exhaust_ui.h"
#include "exhaust_workspace.h"

static int failures;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

typedef struct Strip { int n; uint8_t px[64][3]; } Strip;

/* The pixels across a widget at its middle row. */
static Strip strip_of(ExRenderer *r, const ExWidget *w) {
    Strip s;
    uint8_t *px;
    int iw = 0, ih = 0, x, y = (int)(w->y + w->h / 2.0f);
    memset(&s, 0, sizeof s);
    px = ex_renderer_read_rgb(r, &iw, &ih);
    for (x = (int)w->x; px && x < (int)(w->x + w->w) && s.n < 64; x++) memcpy(s.px[s.n++], px + ((size_t)y * (size_t)iw + (size_t)x) * 3, 3);
    free(px);
    return s;
}
static int is_col(const uint8_t *p, ExColor c) { return abs(p[0] - c.r) <= 2 && abs(p[1] - c.g) <= 2 && abs(p[2] - c.b) <= 2; }
static int count_col(const Strip *s, ExColor c) { int i, n = 0; for (i = 0; i < s->n; i++) if (is_col(s->px[i], c)) n++; return n; }
static int same(const Strip *a, const Strip *b) { int i; if (a->n != b->n) return 0; for (i = 0; i < a->n; i++) if (memcmp(a->px[i], b->px[i], 3)) return 0; return 1; }

static void draw(ExUi *ui, ExRenderer *r, ExWidget *win, const ExTheme *t) {
    ex_renderer_clear(r, ex_theme_color(t, EX_COLOR_BACKGROUND));
    ex_ui_draw(ui, win, 1);
}

int main(void) {
    ExTheme theme;
    ExRenderer *r;
    ExUi *ui;
    ExWorkspace *ws = ex_ws_create();
    ExWidget *win, *sb, *edge, *div, *main;
    Strip shown, hidden, drag;
    ExColor border, accent, bg;
    float divw;

    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    SDL_SetHint(SDL_HINT_RENDER_DRIVER, "software");
    ex_theme_init_builtin(&theme, EX_THEME_DARK);
    r = ex_renderer_create("sidebar handle", 600, 300);
    if (!r) return 1;
    ui = ex_ui_create(r, &theme, 16.0f);
    win = ex_widget_box(ui, 0, "window");
    win->width = ex_size_grow(); win->height = ex_size_grow();
    sb = ex_sidebar_create(ui, ws, EX_SIDE_LEFT, ex_widget_label(ui, "files"), "Left sidebar");
    edge = ex_sidebar_edge_create(sb);
    div = ex_sidebar_divider_create(sb);
    main = ex_widget_box(ui, 1, "main");
    main->width = ex_size_grow(); main->height = ex_size_grow();
    ex_widget_add(win, edge);                                               /* the order of the window: the handle, the sidebar, its divider, the text */
    ex_widget_add(win, sb);
    ex_widget_add(win, div);
    ex_widget_add(win, main);
    border = ex_theme_color(&theme, EX_COLOR_BORDER);
    accent = ex_theme_color(&theme, EX_COLOR_ACCENT);
    bg = ex_theme_color(&theme, EX_COLOR_BACKGROUND);

    ex_ws_set_sidebar(ws, EX_SIDE_LEFT, 1, 220);
    ex_sidebar_sync(sb);
    ex_ui_layout(ui, win, 600, 300);
    draw(ui, r, win, &theme);
    CHECK(edge->hidden && !div->hidden);
    shown = strip_of(r, div);
    divw = div->w;
    CHECK(shown.n >= 4 && count_col(&shown, border) == 1 && count_col(&shown, bg) == shown.n - 1);          /* a thin line in a narrow strip */

    ex_ws_set_sidebar(ws, EX_SIDE_LEFT, 0, 220);
    ex_sidebar_sync(sb);
    ex_ui_layout(ui, win, 600, 300);
    draw(ui, r, win, &theme);
    CHECK(!edge->hidden && div->hidden);
    hidden = strip_of(r, edge);
    CHECK(edge->w == divw);                                                /* as wide as the divider's strip... */
    CHECK(same(&shown, &hidden));                                            /* ...and the same pixels across: no solid bar */
    CHECK(count_col(&hidden, border) == 1 && count_col(&hidden, bg) == hidden.n - 1);

    /* pressed, the line is the accent colour (as the divider's is while it is dragged), and back to the border colour when let go */
    ex_ui_mouse(ui, win, EX_MOUSE_DOWN, edge->x + edge->w / 2.0f, 150.0f, 0, 1);
    ex_sidebar_sync(sb);
    draw(ui, r, win, &theme);
    drag = strip_of(r, edge);
    CHECK(count_col(&drag, accent) == 1 && count_col(&drag, border) == 0);
    ex_ui_mouse(ui, win, EX_MOUSE_UP, edge->x + edge->w / 2.0f, 150.0f, 0, 1);
    ex_ws_set_sidebar(ws, EX_SIDE_LEFT, 0, 220);
    ex_sidebar_sync(sb);
    ex_ui_layout(ui, win, 600, 300);
    draw(ui, r, win, &theme);
    drag = strip_of(r, edge);
    CHECK(!edge->hidden && count_col(&drag, border) == 1);

    ex_widget_free(win);
    ex_ui_free(ui);
    ex_renderer_destroy(r);
    ex_ws_free(ws);
    if (failures) { fprintf(stderr, "sidebar_handle: %d failure(s)\n", failures); return 1; }
    printf("sidebar_handle: ok\n");
    return 0;
}
