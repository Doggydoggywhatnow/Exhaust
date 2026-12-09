/* tooltips: the name of an icon button appears as simple white-grey text, in the middle of a grey box, below the pointer (in the theme's colors.tooltip_text on
 * colors.tooltip_background) after the pointer has rested on the button; a click, a key, the pointer leaving, and the button going away put it away; only buttons that
 * show an icon (not an entry of a popup menu) have one; it stays inside the window (above the pointer near the bottom edge). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "exhaust_ui.h"
#include "exhaust_statusbar.h"

static int failures;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

#define W 420
#define H 300

typedef struct Box { int x0, y0, x1, y1; long n; } Box;

/* The pixels of this colour (within tol): where they are, in the rectangle x0..x1, y0..y1 (the whole window if x1 < 0). */
static Box find_in(ExRenderer *r, ExColor c, int tol, int rx0, int ry0, int rx1, int ry1) {
    Box b = { 9999, 9999, -1, -1, 0 };
    uint8_t *px;
    int w = 0, h = 0, x, y;
    px = ex_renderer_read_rgb(r, &w, &h);
    if (rx1 < 0) { rx0 = 0; ry0 = 0; rx1 = 99999; ry1 = 99999; }
    for (y = 0; px && y < h; y++)
        for (x = 0; x < w; x++) {
            const uint8_t *p = px + ((size_t)y * (size_t)w + (size_t)x) * 3;
            if (x < rx0 || x > rx1 || y < ry0 || y > ry1) continue;
            if (abs(p[0] - c.r) <= tol && abs(p[1] - c.g) <= tol && abs(p[2] - c.b) <= tol) { if (x < b.x0) b.x0 = x; if (x > b.x1) b.x1 = x; if (y < b.y0) b.y0 = y; if (y > b.y1) b.y1 = y; b.n++; }
        }
    free(px);
    return b;
}

static Box find(ExRenderer *r, ExColor c, int tol) { return find_in(r, c, tol, 0, 0, -1, -1); }
static void draw(ExUi *ui, ExRenderer *r, ExWidget *root, const ExTheme *t) { ex_renderer_clear(r, ex_theme_color(t, EX_COLOR_BACKGROUND)); ex_ui_draw(ui, root, 1); }
static float cx(const ExWidget *w) { return w->x + w->w / 2.0f; }
static float cy(const ExWidget *w) { return w->y + w->h / 2.0f; }

int main(void) {
    ExTheme dark, light;
    ExRenderer *r;
    ExUi *ui;
    ExWidget *root, *top, *sort, *plain, *menu, *low, *right, *flat, *xmark, *cut;
    ExColor bg, fg;
    Box box, ink;

    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    SDL_SetHint(SDL_HINT_RENDER_DRIVER, "software");
    ex_theme_init_builtin(&dark, EX_THEME_DARK);
    ex_theme_init_builtin(&light, EX_THEME_LIGHT);
    r = ex_renderer_create("tooltips", W, H);
    if (!r) return 1;
    ui = ex_ui_create(r, &dark, 16.0f);
    root = ex_widget_box(ui, 1, "root");
    root->width = ex_size_grow(); root->height = ex_size_grow();
    top = ex_widget_box(ui, 0, "top");
    top->pad_x = 2.0f; top->pad_y = 2.0f; top->gap = 2.0f;
    sort = ex_widget_button(ui, "Sort", NULL, NULL);        ex_widget_set_icon(sort, EX_ICON_SORT);
    plain = ex_widget_button(ui, "Plain", NULL, NULL);
    menu = ex_widget_button(ui, "Menu entry", NULL, NULL);  ex_widget_set_icon(menu, EX_ICON_COPY); menu->menu_item = 1;
    flat = ex_widget_button(ui, "Flat", NULL, NULL);        ex_widget_set_icon(flat, EX_ICON_GEAR); flat->bg_token = -1; flat->border_token = -1;     /* like a ribbon button */
    ex_widget_add(top, sort); ex_widget_add(top, plain); ex_widget_add(top, menu);
    ex_widget_add(top, flat);
    xmark = ex_widget_button(ui, "\xC3\x97", NULL, NULL); free(xmark->name); xmark->name = malloc(16); if (xmark->name) strcpy(xmark->name, "Close Note"); xmark->tooltip = 1;   /* like a tab's x */
    ex_widget_add(top, xmark);
    cut = ex_widget_button(ui, "A long ti\xE2\x80\xA6", NULL, NULL); ex_widget_set_full(cut, "A long title of a note");   /* like a tab whose title was cut */
    ex_widget_add(top, cut);
    ex_widget_add(root, top);
    {   /* a button at the bottom edge and one at the right edge */
        ExWidget *spacer = ex_widget_box(ui, 1, "spacer"), *row = ex_widget_box(ui, 0, "row");
        spacer->width = ex_size_grow(); spacer->height = ex_size_grow();
        low = ex_widget_button(ui, "Low", NULL, NULL);       ex_widget_set_icon(low, EX_ICON_TRASH);
        right = ex_widget_button(ui, "A long name at the right edge", NULL, NULL); ex_widget_set_icon(right, EX_ICON_GEAR);
        row->width = ex_size_grow(); row->align_x = 2;                          /* the button at the right */
        ex_widget_add(row, right);
        ex_widget_add(root, spacer);
        ex_widget_add(root, row);
        ex_widget_add(root, low);
    }
    ex_ui_layout(ui, root, W, H);
    bg = ex_theme_color(&dark, EX_COLOR_TOOLTIP_BACKGROUND);
    fg = ex_theme_color(&dark, EX_COLOR_TOOLTIP_TEXT);

    /* with no delay it shows with the first draw after the pointer is over an icon button: below the pointer, as wide as its text and a margin, with the text in the middle */
    ex_ui_set_tooltip_delay(ui, 0);
    draw(ui, r, root, &dark);
    CHECK(ex_ui_tooltip_text(ui) == NULL && find(r, bg, 0).n == 0);          /* nothing before the pointer is on a button */
    ex_ui_pointer_moved(ui, root, cx(sort), cy(sort));
    draw(ui, r, root, &dark);
    CHECK(ex_ui_tooltip_text(ui) && !strcmp(ex_ui_tooltip_text(ui), "Sort"));
    box = find(r, bg, 0);
    CHECK(box.n > 200);
    CHECK((float)box.y0 > cy(sort) + 8.0f);                                  /* below the pointer, not over the button it is on */
    CHECK(((float)(box.x0 + box.x1) / 2.0f) > cx(sort) - 3.0f && ((float)(box.x0 + box.x1) / 2.0f) < cx(sort) + 3.0f);   /* centred on the pointer (nothing pushed it) */
    ink = find_in(r, fg, 40, box.x0, box.y0, box.x1, box.y1);
    CHECK(ink.n > 10 && ink.x0 >= box.x0 + 4 && ink.x1 <= box.x1 - 4 && ink.y0 >= box.y0 && ink.y1 <= box.y1);        /* white-grey text inside the grey box */
    CHECK(abs((ink.x0 + ink.x1) - (box.x0 + box.x1)) <= 5);                  /* and in the middle of it */
    CHECK(abs((ink.y0 + ink.y1) - (box.y0 + box.y1)) <= 7);

    /* the colours are the theme's: another theme, other colours */
    ex_ui_set_theme(ui, &light);
    draw(ui, r, root, &light);
    CHECK(find(r, ex_theme_color(&light, EX_COLOR_TOOLTIP_BACKGROUND), 0).n > 200 && find(r, bg, 0).n == 0);
    ex_ui_set_theme(ui, &dark);

    /* the pointer rests first: nothing until the delay has passed */
    ex_ui_pointer_moved(ui, root, 2.0f, 2.0f);                               /* off the button */
    draw(ui, r, root, &dark);
    CHECK(ex_ui_tooltip_text(ui) == NULL && find(r, bg, 0).n == 0);
    ex_ui_set_tooltip_delay(ui, 250);
    ex_ui_pointer_moved(ui, root, cx(sort), cy(sort));
    draw(ui, r, root, &dark);
    CHECK(ex_ui_tooltip_text(ui) == NULL && find(r, bg, 0).n == 0);          /* just arrived */
    SDL_Delay(300);
    draw(ui, r, root, &dark);
    CHECK(ex_ui_tooltip_text(ui) != NULL && find(r, bg, 0).n > 200);
    ex_ui_set_tooltip_delay(ui, 0);

    /* a click, a key and the hide call put it away, and it stays away while the pointer stays on the button */
    ex_ui_mouse(ui, root, EX_MOUSE_DOWN, cx(sort), cy(sort), 0, 1);
    ex_ui_mouse(ui, root, EX_MOUSE_UP, cx(sort), cy(sort), 0, 1);
    draw(ui, r, root, &dark);
    CHECK(ex_ui_tooltip_text(ui) == NULL && find(r, bg, 0).n == 0);
    ex_ui_pointer_moved(ui, root, cx(sort) + 1.0f, cy(sort));
    draw(ui, r, root, &dark);
    CHECK(ex_ui_tooltip_text(ui) == NULL);
    ex_ui_pointer_moved(ui, root, 2.0f, 2.0f);                               /* away and back: it shows again */
    ex_ui_pointer_moved(ui, root, cx(sort), cy(sort));
    draw(ui, r, root, &dark);
    CHECK(ex_ui_tooltip_text(ui) != NULL);
    ex_ui_key(ui, EX_KEY_DOWN, 0);
    draw(ui, r, root, &dark);
    CHECK(ex_ui_tooltip_text(ui) == NULL);
    ex_ui_pointer_moved(ui, root, 2.0f, 2.0f);
    ex_ui_pointer_moved(ui, root, cx(sort), cy(sort));
    draw(ui, r, root, &dark);
    CHECK(ex_ui_tooltip_text(ui) != NULL);
    ex_ui_tooltip_hide(ui);
    draw(ui, r, root, &dark);
    CHECK(ex_ui_tooltip_text(ui) == NULL && find(r, bg, 0).n == 0);

    /* ISSUES 115 (a): Tab onto an icon button shows its name too, below the button's middle; Tab onto an entry of a menu does not */
    ex_ui_pointer_moved(ui, root, W / 2.0f, H / 2.0f);
    ex_ui_set_focus(ui, plain);
    ex_ui_key(ui, EX_KEY_TAB, 0);
    draw(ui, r, root, &dark);
    CHECK(ex_ui_focus(ui) == menu && ex_ui_tooltip_text(ui) == NULL);
    ex_ui_key(ui, EX_KEY_TAB, 0);
    draw(ui, r, root, &dark);
    box = find(r, bg, 0);
    CHECK(ex_ui_focus(ui) == flat && ex_ui_tooltip_text(ui) && !strcmp(ex_ui_tooltip_text(ui), "Flat") && box.n > 100 && (float)box.y0 > cy(flat));
    ex_ui_key(ui, EX_KEY_DOWN, 0);                                           /* another key puts it away */
    draw(ui, r, root, &dark);
    CHECK(ex_ui_tooltip_text(ui) == NULL);
    ex_ui_set_focus(ui, NULL);

    /* ISSUES 115 (a): a mark that is not words (a tab's x) says its name too */
    ex_ui_pointer_moved(ui, root, cx(xmark), cy(xmark));
    draw(ui, r, root, &dark);
    CHECK(ex_ui_tooltip_text(ui) && !strcmp(ex_ui_tooltip_text(ui), "Close Note") && find(r, bg, 0).n > 100);
    ex_ui_pointer_moved(ui, root, W / 2.0f, H / 2.0f);

    /* a text button whose text was cut with an ellipsis says its whole text; the same button with all of it shown says nothing */
    ex_ui_pointer_moved(ui, root, cx(cut), cy(cut));
    draw(ui, r, root, &dark);
    CHECK(ex_ui_tooltip_text(ui) && !strcmp(ex_ui_tooltip_text(ui), "A long title of a note") && find(r, bg, 0).n > 100);
    ex_ui_pointer_moved(ui, root, W / 2.0f, H / 2.0f);
    ex_widget_set_text(cut, "A long title of a note");
    ex_ui_layout(ui, root, W, H);
    ex_ui_pointer_moved(ui, root, cx(cut), cy(cut));
    draw(ui, r, root, &dark);
    CHECK(ex_ui_tooltip_text(ui) == NULL && find(r, bg, 0).n == 0);
    ex_ui_pointer_moved(ui, root, W / 2.0f, H / 2.0f);
    ex_widget_set_full(plain, "Plain");                                         /* knowing its whole text is not enough: the text must be cut */
    ex_ui_pointer_moved(ui, root, cx(plain), cy(plain));
    draw(ui, r, root, &dark);
    CHECK(ex_ui_tooltip_text(ui) == NULL);
    ex_ui_pointer_moved(ui, root, W / 2.0f, H / 2.0f);

    /* a button with no icon, an entry of a popup menu and the blank have none */
    ex_ui_pointer_moved(ui, root, cx(plain), cy(plain));
    draw(ui, r, root, &dark);
    CHECK(ex_ui_tooltip_text(ui) == NULL && find(r, bg, 0).n == 0);
    ex_ui_pointer_moved(ui, root, cx(menu), cy(menu));
    draw(ui, r, root, &dark);
    CHECK(ex_ui_tooltip_text(ui) == NULL && find(r, bg, 0).n == 0);
    ex_ui_pointer_moved(ui, root, W / 2.0f, H / 2.0f);
    draw(ui, r, root, &dark);
    CHECK(ex_ui_tooltip_text(ui) == NULL);

    /* near the bottom edge it goes above the pointer, near the right edge it is pushed in, and both stay inside the window */
    ex_ui_pointer_moved(ui, root, cx(low), cy(low));
    draw(ui, r, root, &dark);
    box = find(r, bg, 0);
    CHECK(ex_ui_tooltip_text(ui) && !strcmp(ex_ui_tooltip_text(ui), "Low") && box.n > 100 && (float)box.y1 < cy(low) && box.y0 >= 0);
    ex_ui_pointer_moved(ui, root, cx(right), cy(right));
    draw(ui, r, root, &dark);
    box = find(r, bg, 0);
    CHECK(ex_ui_tooltip_text(ui) && box.n > 200 && box.x1 <= W - 4 && box.x0 >= 4 && box.y1 <= H - 4);      /* the whole box, with a margin to the edge: not cut off by it */

    /* ISSUES 115 (c): the button under the pointer is lit as the pointer moves over it, with no press; a flat button has a colour only then; the one the pointer left is not lit */
    {
        ExColor hov = ex_theme_color(&dark, EX_COLOR_SURFACE_HOVER);
        CHECK(hov.r != ex_theme_color(&dark, EX_COLOR_SURFACE).r || hov.g != ex_theme_color(&dark, EX_COLOR_SURFACE).g || hov.b != ex_theme_color(&dark, EX_COLOR_SURFACE).b);
        ex_ui_set_tooltips_enabled(ui, 0);                                    /* the tooltip's grey box is not in the way of the pixels below */
        ex_ui_pointer_moved(ui, root, W / 2.0f, H / 2.0f);
        draw(ui, r, root, &dark);
        CHECK(!sort->hover && !flat->hover);
        CHECK(find_in(r, hov, 0, (int)sort->x, (int)sort->y, (int)(sort->x + sort->w), (int)(sort->y + sort->h)).n == 0);
        ex_ui_pointer_moved(ui, root, cx(sort), cy(sort));
        draw(ui, r, root, &dark);
        CHECK(sort->hover && !flat->hover && !plain->hover);
        CHECK(find_in(r, hov, 0, (int)sort->x + 3, (int)cy(sort), (int)sort->x + 4, (int)cy(sort)).n > 0);     /* the lit button is drawn in the hover colour */
        ex_ui_pointer_moved(ui, root, cx(flat), cy(flat));                    /* onto the next one: this one is lit and the other is not */
        draw(ui, r, root, &dark);
        CHECK(!sort->hover && flat->hover);
        CHECK(find_in(r, hov, 0, (int)sort->x + 3, (int)cy(sort), (int)sort->x + 4, (int)cy(sort)).n == 0);
        CHECK(find_in(r, hov, 0, (int)flat->x + 3, (int)cy(flat), (int)flat->x + 4, (int)cy(flat)).n > 0);       /* a flat button too */
        ex_ui_pointer_moved(ui, root, W / 2.0f, H / 2.0f);                    /* off every button: none is lit */
        draw(ui, r, root, &dark);
        CHECK(!sort->hover && !flat->hover);
        CHECK(find_in(r, hov, 0, (int)flat->x + 3, (int)cy(flat), (int)flat->x + 4, (int)cy(flat)).n == 0);
        ex_ui_pointer_moved(ui, root, cx(flat), cy(flat));
        CHECK(flat->hover);
        ex_ui_pointer_left(ui);                                               /* the pointer left the window */
        draw(ui, r, root, &dark);
        CHECK(!flat->hover && find_in(r, hov, 0, (int)flat->x + 3, (int)cy(flat), (int)flat->x + 4, (int)cy(flat)).n == 0);
        plain->disabled = 1;                                                  /* a button that does nothing is not lit */
        ex_ui_pointer_moved(ui, root, cx(plain), cy(plain));
        CHECK(!plain->hover);
        plain->disabled = 0;
        ex_ui_set_tooltips_enabled(ui, 1);
    }

    /* ISSUES 115 (b): with tooltips off none appears, however long the pointer rests; on again, it does */
    ex_ui_pointer_moved(ui, root, 2.0f, 2.0f);
    ex_ui_set_tooltips_enabled(ui, 0);
    ex_ui_pointer_moved(ui, root, cx(sort), cy(sort));
    draw(ui, r, root, &dark);
    CHECK(ex_ui_tooltip_text(ui) == NULL && find(r, bg, 0).n == 0);
    ex_ui_set_tooltips_enabled(ui, 1);
    ex_ui_pointer_moved(ui, root, 2.0f, 2.0f);
    ex_ui_pointer_moved(ui, root, cx(sort), cy(sort));
    draw(ui, r, root, &dark);
    CHECK(ex_ui_tooltip_text(ui) != NULL);
    ex_ui_set_tooltips_enabled(ui, 0);                                       /* turned off while one shows: it goes away */
    draw(ui, r, root, &dark);
    CHECK(ex_ui_tooltip_text(ui) == NULL && find(r, bg, 0).n == 0);
    ex_ui_set_tooltips_enabled(ui, 1);

    /* a button that is gone takes its tooltip with it */
    ex_ui_pointer_moved(ui, root, cx(sort), cy(sort));
    draw(ui, r, root, &dark);
    CHECK(ex_ui_tooltip_text(ui) != NULL);
    ex_ui_release(ui, sort);
    draw(ui, r, root, &dark);
    CHECK(ex_ui_tooltip_text(ui) == NULL && find(r, bg, 0).n == 0);

    ex_widget_free(root);

    {   /* ISSUES 115: the status bar's message, cut short at a narrow window, says all of itself; a message that fits says nothing */
        const char *msg = "A long message of the status bar that is much wider than the narrow window it is shown in, so it is cut with an ellipsis";
        ExStatusBar *sb = ex_statusbar_create(ui);
        ExWidget *page = ex_widget_box(ui, 1, "page"), *fill = ex_widget_box(ui, 0, "fill"), *ml;
        page->width = ex_size_grow(); page->height = ex_size_grow();
        fill->width = ex_size_grow(); fill->height = ex_size_grow();
        ex_widget_add(page, fill);
        ex_widget_add(page, ex_statusbar_widget(sb));
        ml = ex_statusbar_message_label(sb);
        ex_statusbar_message(sb, msg);
        ex_ui_layout(ui, page, 300, H);
        draw(ui, r, page, &dark);                                            /* the tick cuts what is drawn to the room */
        ex_ui_layout(ui, page, 300, H);
        CHECK(ml->text && strlen(ml->text) < strlen(msg));
        ex_ui_pointer_moved(ui, page, ml->x + 20.0f, cy(ml));
        draw(ui, r, page, &dark);
        CHECK(ex_ui_tooltip_text(ui) && !strcmp(ex_ui_tooltip_text(ui), msg));
        ex_ui_pointer_moved(ui, page, 150.0f, 10.0f);
        draw(ui, r, page, &dark);
        CHECK(ex_ui_tooltip_text(ui) == NULL);
        ex_statusbar_message(sb, "Short");
        ex_ui_layout(ui, page, 300, H);
        draw(ui, r, page, &dark);
        ex_ui_pointer_moved(ui, page, ml->x + 10.0f, cy(ml));
        draw(ui, r, page, &dark);
        CHECK(ex_ui_tooltip_text(ui) == NULL);
        ex_widget_free(page);
        ex_statusbar_free(sb);
    }
    ex_ui_free(ui);
    ex_renderer_destroy(r);
    ex_theme_free(&dark); ex_theme_free(&light);
    if (failures) { fprintf(stderr, "tooltips: %d failure(s)\n", failures); return 1; }
    printf("tooltips: ok\n");
    return 0;
}
