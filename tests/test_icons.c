/* icon_extent / svg_icons: the icons are SVG files (data/icons/) drawn by nanosvg at the size they are shown at. Every icon draws something at every size from 12 to 300
 * pixels and is as large there as the box allows (it scales: the ink at 96 pixels is twice that at 48); the six icons of the right sidebar's tab row keep a margin to the
 * edge of their box, so the outline of an icon never meets the ring a focused or selected button draws around it (the file properties icon was a square frame the size of
 * its box); the colour of the button, with its alpha, is what the icon is drawn in; an icon at a size is made once for a renderer, and the textures go with their renderer. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "exhaust_ui.h"

static int failures;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

typedef struct Ink { int x0, y0, x1, y1; long n; int maxr, maxg, maxb; } Ink;

static Ink measure(ExRenderer *r, int thr) {
    Ink k = { 9999, 9999, -1, -1, 0, 0, 0, 0 };
    uint8_t *px;
    int w = 0, h = 0, x, y;
    px = ex_renderer_read_rgb(r, &w, &h);
    for (y = 0; px && y < h; y++)
        for (x = 0; x < w; x++) {
            const uint8_t *p = px + ((size_t)y * (size_t)w + (size_t)x) * 3;
            if (p[0] > thr || p[1] > thr || p[2] > thr) { if (x < k.x0) k.x0 = x; if (x > k.x1) k.x1 = x; if (y < k.y0) k.y0 = y; if (y > k.y1) k.y1 = y; k.n++; }
            if (p[0] > k.maxr) k.maxr = p[0];
            if (p[1] > k.maxg) k.maxg = p[1];
            if (p[2] > k.maxb) k.maxb = p[2];
        }
    free(px);
    return k;
}

static ExColor col(int r, int g, int b, int a) { ExColor c; c.r = (uint8_t)r; c.g = (uint8_t)g; c.b = (uint8_t)b; c.a = (uint8_t)a; return c; }

int main(void) {
    static const int tab_icons[6] = { EX_ICON_BACKLINKS, EX_ICON_LINKS, EX_ICON_TAGS, EX_ICON_PROPERTIES, EX_ICON_FILE_PROPERTIES, EX_ICON_OUTLINE };
    static const int sizes[6] = { 12, 16, 24, 48, 96, 300 };
    ExRenderer *r, *r2;
    int icon, k;
    unsigned long made0, made1, made2, drawn0;

    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    SDL_SetHint(SDL_HINT_RENDER_DRIVER, "software");
    r = ex_renderer_create("icons", 360, 360);
    if (!r) return 1;

    /* every icon draws at every size, fills its box about as far as the other icons do, and scales */
    for (icon = EX_ICON_FILES; icon <= EX_ICON_VOLUME; icon++) {
        Ink a = { 0 }, b = { 0 };
        for (k = 0; k < 6; k++) {
            Ink n;
            ex_renderer_clear(r, col(0, 0, 0, 255));
            ex_icon_draw(r, icon, 30.0f, 30.0f, (float)sizes[k], (float)sizes[k], col(255, 255, 255, 255));
            n = measure(r, 40);
            if (n.n == 0) { fprintf(stderr, "icon %d draws nothing at %d px\n", icon, sizes[k]); failures++; continue; }
            if (n.x0 < 30 || n.y0 < 30 || n.x1 > 30 + sizes[k] || n.y1 > 30 + sizes[k]) { fprintf(stderr, "icon %d draws outside its box at %d px\n", icon, sizes[k]); failures++; }
            if (sizes[k] == 48) a = n;
            if (sizes[k] == 96) b = n;
        }
        if (a.n && b.n) {                                                    /* twice the size, twice the ink's width and height (within a few pixels) */
            int wa = a.x1 - a.x0 + 1, ha = a.y1 - a.y0 + 1, wb = b.x1 - b.x0 + 1, hb = b.y1 - b.y0 + 1;
            if (abs(wb - 2 * wa) > 4 || abs(hb - 2 * ha) > 4) { fprintf(stderr, "icon %d does not scale: %dx%d at 48, %dx%d at 96\n", icon, wa, ha, wb, hb); failures++; }
            if (wa < 20 && ha < 20) { fprintf(stderr, "icon %d is small in its box: %dx%d of 48\n", icon, wa, ha); failures++; }
        }
    }

    /* the six icons of the tab row keep a margin of 5 % to the edge of their box */
    for (k = 0; k < 6; k++) {
        Ink n;
        ex_renderer_clear(r, col(0, 0, 0, 255));
        ex_icon_draw(r, tab_icons[k], 30.0f, 30.0f, 48.0f, 48.0f, col(255, 255, 255, 255));
        n = measure(r, 40);
        if (!(n.n && (float)(n.x0 - 30) >= 2.4f && (float)(n.y0 - 30) >= 2.4f && (float)(30 + 47 - n.x1) >= 2.4f && (float)(30 + 47 - n.y1) >= 2.4f)) {
            fprintf(stderr, "tab icon %d reaches the edge of its box (ink %d..%d x %d..%d)\n", tab_icons[k], n.x0, n.x1, n.y0, n.y1);
            failures++;
        }
    }

    /* the colour is the button's, and so is its alpha */
    {
        Ink red, half;
        ex_renderer_clear(r, col(0, 0, 0, 255));
        ex_icon_draw(r, EX_ICON_PLAY, 30.0f, 30.0f, 48.0f, 48.0f, col(200, 30, 20, 255));
        red = measure(r, 10);
        CHECK(red.maxr >= 190 && red.maxr <= 205 && red.maxg >= 26 && red.maxg <= 34 && red.maxb >= 17 && red.maxb <= 23);
        ex_renderer_clear(r, col(0, 0, 0, 255));
        ex_icon_draw(r, EX_ICON_PLAY, 30.0f, 30.0f, 48.0f, 48.0f, col(200, 30, 20, 128));
        half = measure(r, 10);
        CHECK(half.maxr >= 90 && half.maxr <= 110);                          /* half the alpha, half the brightness on black */
    }

    /* a box that is not whole pixels: the icon is made for the nearest whole size and put on whole pixels */
    ex_renderer_clear(r, col(0, 0, 0, 255));
    ex_icon_draw(r, EX_ICON_GEAR, 3.3f, 4.7f, 17.6f, 20.2f, col(255, 255, 255, 255));
    CHECK(measure(r, 40).n > 20);
    ex_icon_draw(r, EX_ICON_NONE, 0, 0, 20, 20, col(255, 255, 255, 255));    /* no icon, an unknown one and an empty box draw nothing and do no harm */
    ex_icon_draw(r, 9999, 0, 0, 20, 20, col(255, 255, 255, 255));
    ex_icon_draw(r, EX_ICON_GEAR, 0, 0, 0, 20, col(255, 255, 255, 255));

    /* an icon at a size is made once for a renderer; another size, another icon and another renderer make another */
    ex_icon_stats(&made0, &drawn0);
    ex_icon_draw(r, EX_ICON_TRASH, 100.0f, 100.0f, 31.0f, 31.0f, col(255, 255, 255, 255));
    ex_icon_stats(&made1, NULL);
    CHECK(made1 == made0 + 1);
    ex_icon_draw(r, EX_ICON_TRASH, 140.0f, 100.0f, 31.0f, 31.0f, col(10, 200, 10, 255));
    ex_icon_draw(r, EX_ICON_TRASH, 100.0f, 140.0f, 31.2f, 30.8f, col(255, 255, 255, 255));     /* the same whole size */
    ex_icon_stats(&made2, NULL);
    CHECK(made2 == made1);
    ex_icon_draw(r, EX_ICON_TRASH, 100.0f, 100.0f, 37.0f, 37.0f, col(255, 255, 255, 255));
    ex_icon_stats(&made2, NULL);
    CHECK(made2 == made1 + 1);
    r2 = ex_renderer_create("icons 2", 100, 100);
    CHECK(r2 != NULL);
    if (r2) {
        ex_icon_draw(r2, EX_ICON_TRASH, 10.0f, 10.0f, 31.0f, 31.0f, col(255, 255, 255, 255));
        ex_icon_stats(&made2, NULL);
        CHECK(made2 == made1 + 2);                                           /* textures belong to a renderer */
        ex_renderer_destroy(r2);                                             /* and go with it */
    }
    ex_renderer_clear(r, col(0, 0, 0, 255));
    ex_icon_draw(r, EX_ICON_TRASH, 100.0f, 100.0f, 31.0f, 31.0f, col(255, 255, 255, 255));
    CHECK(measure(r, 40).n > 20);                                            /* the first renderer's are still there */
    ex_icon_stats(NULL, &drawn0);
    CHECK(drawn0 > 10);

    /* for the eyes: EXHAUST_ICON_SHEET=file.ppm writes every icon at 16, 24 and 48 pixels and, big, at 160 (not a check) */
    if (getenv("EXHAUST_ICON_SHEET")) {
        int w = 0, h = 0, n = 0;
        uint8_t *px;
        FILE *f;
        ex_renderer_clear(r, col(24, 25, 36, 255));
        for (icon = EX_ICON_FILES; icon <= EX_ICON_VOLUME; icon++, n++) {
            float x = 6.0f + (float)(n % 10) * 34.0f, y = 6.0f + (float)(n / 10) * 34.0f;
            ex_icon_draw(r, icon, x, y, 24.0f, 24.0f, col(215, 215, 245, 255));
        }
        px = ex_renderer_read_rgb(r, &w, &h);
        f = fopen(getenv("EXHAUST_ICON_SHEET"), "wb");
        if (f && px) { fprintf(f, "P6\n%d %d\n255\n", w, h); fwrite(px, 3, (size_t)w * (size_t)h, f); }
        if (f) fclose(f);
        free(px);
        ex_renderer_clear(r, col(24, 25, 36, 255));
        n = 0;
        for (icon = EX_ICON_FILES; icon <= EX_ICON_VOLUME; icon++, n++) {
            float x = 4.0f + (float)(n % 6) * 58.0f, y = 4.0f + (float)(n / 6) * 58.0f;
            ex_icon_draw(r, icon, x, y, 52.0f, 52.0f, col(215, 215, 245, 255));
        }
        px = ex_renderer_read_rgb(r, &w, &h);
        f = fopen("icon_sheet_big.ppm", "wb");
        if (f && px) { fprintf(f, "P6\n%d %d\n255\n", w, h); fwrite(px, 3, (size_t)w * (size_t)h, f); }
        if (f) fclose(f);
        free(px);
    }

    ex_renderer_destroy(r);
    if (failures) { fprintf(stderr, "icon tests: %d failure(s)\n", failures); return 1; }
    printf("icon_extent: ok\n");
    return 0;
}
