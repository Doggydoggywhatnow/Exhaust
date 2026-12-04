/* The icons of the buttons: SVG files (data/icons/, a 24 by 24 grid of white shapes) embedded in the program and drawn by nanosvg at the size they are shown at, so an
 * icon is as sharp at any interface size or zoom as at 16 pixels. The file is a mask: the pixels it makes are multiplied by the colour the button gives (its text colour,
 * the accent colour when selected...), so icons follow the theme. An icon at a size is made once into a texture and kept for the renderer it was drawn on (at most
 * ICON_CACHE of them; the one used longest ago goes first). Every button that shows an icon keeps its accessible name. */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "exhaust_ui.h"
#include "nanosvg.h"
#include "nanosvgrast.h"

/* The icon files, in the order of ExIcon (the CMake list ICON_NAMES embeds the same names). */
#define ICON_LIST(X) \
    X(EX_ICON_FILES, files) X(EX_ICON_SEARCH, search) X(EX_ICON_BOOKMARK, bookmark) X(EX_ICON_BACKLINKS, backlinks) X(EX_ICON_LINKS, links) X(EX_ICON_TAGS, tags) \
    X(EX_ICON_PROPERTIES, properties) X(EX_ICON_FILE_PROPERTIES, file_properties) X(EX_ICON_OUTLINE, outline) X(EX_ICON_FOOTNOTES, footnotes) X(EX_ICON_NEW_NOTE, new_note) \
    X(EX_ICON_NEW_FOLDER, new_folder) X(EX_ICON_SORT, sort) X(EX_ICON_EXPAND, expand) X(EX_ICON_MORE, more) X(EX_ICON_PALETTE, palette) X(EX_ICON_GRAPH, graph) \
    X(EX_ICON_CANVAS, canvas) X(EX_ICON_THEME, theme) X(EX_ICON_SIDEBAR_LEFT, sidebar_left) X(EX_ICON_SIDEBAR_RIGHT, sidebar_right) X(EX_ICON_MODE, mode) \
    X(EX_ICON_TRASH, trash) X(EX_ICON_COPY, copy) X(EX_ICON_EXTERNAL, external) X(EX_ICON_MOVE, move) X(EX_ICON_CLIPBOARD, clipboard) X(EX_ICON_CHEVRON_RIGHT, chevron_right) \
    X(EX_ICON_CHEVRON_DOWN, chevron_down) X(EX_ICON_GEAR, gear) X(EX_ICON_WAND, wand) X(EX_ICON_ARROW_LEFT, arrow_left) X(EX_ICON_ARROW_RIGHT, arrow_right) X(EX_ICON_BOOK, book) \
    X(EX_ICON_PLAY, play) X(EX_ICON_PAUSE, pause) X(EX_ICON_VOLUME, volume)

#define DECLARE(icon, name) extern const unsigned char ex_icon_svg_##name[]; extern const unsigned long ex_icon_svg_##name##_len;
ICON_LIST(DECLARE)
#undef DECLARE

/* The file of an icon: its bytes and their number. */
static int file_of(int icon, const unsigned char **data, unsigned long *len) {
    switch (icon) {
#define CASE(i, name) case i: *data = ex_icon_svg_##name; *len = ex_icon_svg_##name##_len; return 1;
    ICON_LIST(CASE)
#undef CASE
    default: return 0;
    }
}

#define ICON_MAX 64
#define ICON_CACHE 256
typedef struct IconEntry { int icon, px; ExTexture *tex; unsigned long used; } IconEntry;
typedef struct IconCache { IconEntry e[ICON_CACHE]; size_t n; unsigned long tick; } IconCache;

static NSVGimage *g_img[ICON_MAX];                 /* each file parsed once, when it is first drawn */
static unsigned char g_tried[ICON_MAX];
static NSVGrasterizer *g_rast;
static unsigned long g_made, g_drawn;

static NSVGimage *image_of(int icon) {
    const unsigned char *data;
    unsigned long n;
    char *copy;
    if (icon <= 0 || icon >= ICON_MAX) return NULL;
    if (g_img[icon] || g_tried[icon]) return g_img[icon];
    g_tried[icon] = 1;
    if (!file_of(icon, &data, &n)) return NULL;
    copy = malloc(n + 1);                                                       /* nanosvg edits the text it parses */
    if (!copy) return NULL;
    memcpy(copy, data, n);
    copy[n] = 0;
    g_img[icon] = nsvgParse(copy, "px", 96.0f);
    free(copy);
    return g_img[icon];
}

static void cache_free(ExRenderer *r, void *p) {
    IconCache *c = p;
    size_t i;
    (void)r;
    if (!c) return;
    for (i = 0; i < c->n; i++) ex_texture_free(c->e[i].tex);
    free(c);
}

/* The icon at px by px pixels as a texture of white shapes (made now if it is not there). */
static ExTexture *texture_for(ExRenderer *r, int icon, int px) {
    IconCache *c = ex_renderer_cache(r);
    NSVGimage *img;
    uint8_t *buf;
    ExTexture *tex;
    size_t i, slot;
    if (!c) {
        c = calloc(1, sizeof *c);
        if (!c) return NULL;
        ex_renderer_set_cache(r, c, cache_free);
    }
    for (i = 0; i < c->n; i++)
        if (c->e[i].icon == icon && c->e[i].px == px) { c->e[i].used = ++c->tick; return c->e[i].tex; }
    img = image_of(icon);
    if (!img || img->width <= 0.0f) return NULL;
    if (!g_rast) g_rast = nsvgCreateRasterizer();
    if (!g_rast) return NULL;
    buf = calloc((size_t)px * (size_t)px, 4);
    if (!buf) return NULL;
    nsvgRasterize(g_rast, img, 0.0f, 0.0f, (float)px / img->width, buf, px, px, px * 4);
    tex = ex_texture_create(r, px, px);
    if (!tex || ex_texture_update_rows(tex, buf, 0, px) != 0) { ex_texture_free(tex); free(buf); return NULL; }
    free(buf);
    g_made++;
    if (c->n < ICON_CACHE) slot = c->n++;
    else {                                                                      /* full: the one used longest ago goes */
        slot = 0;
        for (i = 1; i < c->n; i++) if (c->e[i].used < c->e[slot].used) slot = i;
        ex_texture_free(c->e[slot].tex);
    }
    c->e[slot].icon = icon; c->e[slot].px = px; c->e[slot].tex = tex; c->e[slot].used = ++c->tick;
    return tex;
}

void ex_icon_stats(unsigned long *made, unsigned long *drawn) { if (made) *made = g_made; if (drawn) *drawn = g_drawn; }

/* Draws icon (ExIcon) in the box x, y, w, h, as large as the box's shorter side, in the colour c. */
void ex_icon_draw(ExRenderer *r, int icon, float x, float y, float w, float h, ExColor c) {
    float s = w < h ? w : h;
    int px = (int)lroundf(s);
    ExTexture *tex;
    if (icon <= 0 || icon >= ICON_MAX || px < 1 || px > 4096) return;
    tex = texture_for(r, icon, px);
    if (!tex) return;
    g_drawn++;
    ex_texture_draw_color(r, tex, roundf(x + w / 2.0f - (float)px / 2.0f), roundf(y + h / 2.0f - (float)px / 2.0f), (float)px, (float)px, c, 0);   /* whole pixels: the icon is as sharp as it can be */
}
