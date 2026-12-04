/* icon_extent: the drawn icons of the right sidebar's tab row (backlinks, links, tags, properties, file properties, outline) keep a margin to the edge of their box, so the
 * outline of an icon never meets the ring a focused or selected button draws around it (the file properties icon was a square frame the size of its box and looked like a
 * second border inside the button's). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "exhaust_ui.h"

static int failures;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

int main(void) {
    static const int icons[6] = { EX_ICON_BACKLINKS, EX_ICON_LINKS, EX_ICON_TAGS, EX_ICON_PROPERTIES, EX_ICON_FILE_PROPERTIES, EX_ICON_OUTLINE };
    static const char *names[6] = { "backlinks", "links", "tags", "properties", "file properties", "outline" };
    ExRenderer *r;
    const float bx = 30.0f, by = 30.0f, bs = 48.0f;
    size_t k;

    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    SDL_SetHint(SDL_HINT_RENDER_DRIVER, "software");
    r = ex_renderer_create("icons", 120, 120);
    if (!r) return 1;
    for (k = 0; k < 6; k++) {
        uint8_t *px;
        int w = 0, h = 0, x, y, x0 = 9999, y0 = 9999, x1 = -1, y1 = -1;
        ExColor black = { 0, 0, 0, 255 }, white = { 255, 255, 255, 255 };
        ex_renderer_clear(r, black);
        ex_icon_draw(r, icons[k], bx, by, bs, bs, white);
        px = ex_renderer_read_rgb(r, &w, &h);
        CHECK(px != NULL);
        for (y = 0; px && y < h; y++)
            for (x = 0; x < w; x++)
                if (px[((size_t)y * (size_t)w + (size_t)x) * 3] > 40) { if (x < x0) x0 = x; if (x > x1) x1 = x; if (y < y0) y0 = y; if (y > y1) y1 = y; }
        free(px);
        if (x1 < 0) { fprintf(stderr, "%s: nothing drawn\n", names[k]); failures++; continue; }
        if (!((float)(x0 - bx) >= 0.05f * bs && (float)(y0 - by) >= 0.05f * bs && (bx + bs - 1 - (float)x1) >= 0.05f * bs && (by + bs - 1 - (float)y1) >= 0.05f * bs)) {
            fprintf(stderr, "%s: the icon reaches the edge of its box (ink %d..%d x %d..%d in the box %g..%g)\n", names[k], x0, x1, y0, y1, bx, bx + bs);
            failures++;
        }
    }
    ex_renderer_destroy(r);
    if (failures) { fprintf(stderr, "icon_extent: %d failure(s)\n", failures); return 1; }
    printf("icon_extent: ok\n");
    return 0;
}
