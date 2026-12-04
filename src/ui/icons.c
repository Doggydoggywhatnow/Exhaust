/* The icons of the buttons (sub-slice 4d), drawn with the renderer's rectangles and triangles in the text color of the
 * button, so they follow the theme and the interface size. Each fits a square of side s; every button that shows one
 * keeps its accessible name. */
#include <math.h>

#include "exhaust_ui.h"

/* A line of the given thickness from (x1, y1) to (x2, y2): two triangles. */
static void line(ExRenderer *r, float x1, float y1, float x2, float y2, float th, ExColor c) {
    float dx = x2 - x1, dy = y2 - y1, len = sqrtf(dx * dx + dy * dy), nx, ny;
    if (len < 0.001f) return;
    nx = -dy / len * th / 2.0f; ny = dx / len * th / 2.0f;
    ex_fill_triangle(r, x1 + nx, y1 + ny, x1 - nx, y1 - ny, x2 + nx, y2 + ny, c);
    ex_fill_triangle(r, x1 - nx, y1 - ny, x2 - nx, y2 - ny, x2 + nx, y2 + ny, c);
}

static void dot(ExRenderer *r, float cx, float cy, float rad, ExColor c) { ex_fill_round_rect(r, cx - rad, cy - rad, 2 * rad, 2 * rad, rad, c); }

/* A ring: a strip of triangles between two circles, with enough steps that it looks round at every size. */
static void ring(ExRenderer *r, float cx, float cy, float rad, float th, ExColor c) {
    int n = (int)ceilf(rad * 2.5f), i;
    float ro = rad + th / 2.0f, ri = rad - th / 2.0f, a0 = 0.0f;
    if (n < 24) n = 24;
    if (n > 96) n = 96;
    if (ri < 0.0f) ri = 0.0f;
    for (i = 1; i <= n; i++) {
        float a1 = (float)i * 6.28318530718f / (float)n;
        float c0 = cosf(a0), s0 = sinf(a0), c1 = cosf(a1), s1 = sinf(a1);
        ex_fill_triangle(r, cx + c0 * ro, cy + s0 * ro, cx + c1 * ro, cy + s1 * ro, cx + c0 * ri, cy + s0 * ri, c);
        ex_fill_triangle(r, cx + c1 * ro, cy + s1 * ro, cx + c1 * ri, cy + s1 * ri, cx + c0 * ri, cy + s0 * ri, c);
        a0 = a1;
    }
}

static void folder(ExRenderer *r, float x, float y, float s, float th, ExColor c) {
    ex_fill_round_rect(r, x + s * 0.12f, y + s * 0.22f, s * 0.36f, s * 0.2f, th, c);                 /* the tab */
    ex_stroke_round_rect(r, x + s * 0.12f, y + s * 0.32f, s * 0.76f, s * 0.5f, th, th, c);          /* the body */
}

static void page(ExRenderer *r, float x, float y, float s, float th, ExColor c) {
    ex_stroke_round_rect(r, x + s * 0.22f, y + s * 0.12f, s * 0.56f, s * 0.76f, th, th, c);
    line(r, x + s * 0.34f, y + s * 0.38f, x + s * 0.66f, y + s * 0.38f, th, c);
    line(r, x + s * 0.34f, y + s * 0.56f, x + s * 0.66f, y + s * 0.56f, th, c);
}

static void plus(ExRenderer *r, float cx, float cy, float a, float th, ExColor c) { line(r, cx - a, cy, cx + a, cy, th, c); line(r, cx, cy - a, cx, cy + a, th, c); }

/* Draws icon (ExIcon) in the box x, y, w, h. */
void ex_icon_draw(ExRenderer *r, int icon, float x, float y, float w, float h, ExColor c) {
    float s = w < h ? w : h, th = fmaxf(1.0f, s / 12.0f);
    x += (w - s) / 2.0f; y += (h - s) / 2.0f;
    switch (icon) {
    case EX_ICON_FILES: folder(r, x, y, s, th, c); break;
    case EX_ICON_SEARCH:
        ring(r, x + s * 0.4f, y + s * 0.4f, s * 0.26f, th * 1.1f, c);                  /* the lens: a true circle */
        line(r, x + s * (0.4f + 0.26f * 0.7071f), y + s * (0.4f + 0.26f * 0.7071f), x + s * 0.86f, y + s * 0.86f, th * 1.3f, c);    /* the handle starts on its edge */
        break;
    case EX_ICON_BOOKMARK:
        ex_fill_triangle(r, x + s * 0.25f, y + s * 0.12f, x + s * 0.75f, y + s * 0.12f, x + s * 0.5f, y + s * 0.62f, c);
        ex_fill_triangle(r, x + s * 0.25f, y + s * 0.12f, x + s * 0.25f, y + s * 0.88f, x + s * 0.5f, y + s * 0.62f, c);
        ex_fill_triangle(r, x + s * 0.75f, y + s * 0.12f, x + s * 0.75f, y + s * 0.88f, x + s * 0.5f, y + s * 0.62f, c);
        break;
    case EX_ICON_BACKLINKS:                                                     /* an arrow into a bar */
        line(r, x + s * 0.22f, y + s * 0.5f, x + s * 0.82f, y + s * 0.5f, th, c);
        line(r, x + s * 0.22f, y + s * 0.5f, x + s * 0.46f, y + s * 0.26f, th, c);
        line(r, x + s * 0.22f, y + s * 0.5f, x + s * 0.46f, y + s * 0.74f, th, c);
        line(r, x + s * 0.14f, y + s * 0.2f, x + s * 0.14f, y + s * 0.8f, th, c);
        break;
    case EX_ICON_LINKS:                                                         /* an arrow out of a bar */
        line(r, x + s * 0.18f, y + s * 0.5f, x + s * 0.78f, y + s * 0.5f, th, c);
        line(r, x + s * 0.78f, y + s * 0.5f, x + s * 0.54f, y + s * 0.26f, th, c);
        line(r, x + s * 0.78f, y + s * 0.5f, x + s * 0.54f, y + s * 0.74f, th, c);
        line(r, x + s * 0.86f, y + s * 0.2f, x + s * 0.86f, y + s * 0.8f, th, c);
        break;
    case EX_ICON_TAGS:                                                          /* a hash sign */
        line(r, x + s * 0.4f, y + s * 0.16f, x + s * 0.32f, y + s * 0.84f, th, c);
        line(r, x + s * 0.68f, y + s * 0.16f, x + s * 0.6f, y + s * 0.84f, th, c);
        line(r, x + s * 0.16f, y + s * 0.38f, x + s * 0.84f, y + s * 0.38f, th, c);
        line(r, x + s * 0.14f, y + s * 0.62f, x + s * 0.82f, y + s * 0.62f, th, c);
        break;
    case EX_ICON_PROPERTIES: {                                                  /* rows with a bullet each */
        int k;
        for (k = 0; k < 3; k++) {
            float yy = y + s * (0.25f + 0.25f * (float)k);
            dot(r, x + s * 0.2f, yy, th * 0.9f, c);
            line(r, x + s * 0.36f, yy, x + s * 0.84f, yy, th, c);
        }
        break;
    }
    case EX_ICON_FILE_PROPERTIES: {                                             /* a page with the rows in it: as tall and as wide as the icons beside it, so its outline never meets the button's own (a square frame the size of the box looked like a second border) */
        int k;
        ex_stroke_round_rect(r, x + s * 0.2f, y + s * 0.1f, s * 0.6f, s * 0.8f, th * 1.2f, th, c);
        for (k = 0; k < 3; k++) {
            float yy = y + s * (0.3f + 0.2f * (float)k);
            dot(r, x + s * 0.33f, yy, th * 0.62f, c);
            line(r, x + s * 0.43f, yy, x + s * 0.67f, yy, th * 0.9f, c);
        }
        break;
    }
    case EX_ICON_OUTLINE: {                                                     /* lines, indented */
        static const float ind[4] = {0.14f, 0.3f, 0.3f, 0.14f};
        int k;
        for (k = 0; k < 4; k++) line(r, x + s * ind[k], y + s * (0.2f + 0.2f * (float)k), x + s * 0.86f, y + s * (0.2f + 0.2f * (float)k), th, c);
        break;
    }
    case EX_ICON_FOOTNOTES:                                                     /* a mark and a line under it */
        line(r, x + s * 0.2f, y + s * 0.3f, x + s * 0.5f, y + s * 0.3f, th, c);
        line(r, x + s * 0.2f, y + s * 0.5f, x + s * 0.8f, y + s * 0.5f, th, c);
        line(r, x + s * 0.2f, y + s * 0.7f, x + s * 0.5f, y + s * 0.7f, th, c);
        dot(r, x + s * 0.76f, y + s * 0.26f, th * 1.1f, c);
        break;
    case EX_ICON_NEW_NOTE: page(r, x, y, s, th, c); plus(r, x + s * 0.76f, y + s * 0.76f, s * 0.14f, th, c); break;
    case EX_ICON_NEW_FOLDER: folder(r, x, y, s, th, c); plus(r, x + s * 0.5f, y + s * 0.6f, s * 0.14f, th, c); break;
    case EX_ICON_SORT:                                                          /* up and down arrows */
        line(r, x + s * 0.32f, y + s * 0.82f, x + s * 0.32f, y + s * 0.2f, th, c);
        ex_fill_triangle(r, x + s * 0.32f, y + s * 0.12f, x + s * 0.16f, y + s * 0.34f, x + s * 0.48f, y + s * 0.34f, c);
        line(r, x + s * 0.68f, y + s * 0.18f, x + s * 0.68f, y + s * 0.8f, th, c);
        ex_fill_triangle(r, x + s * 0.68f, y + s * 0.88f, x + s * 0.52f, y + s * 0.66f, x + s * 0.84f, y + s * 0.66f, c);
        break;
    case EX_ICON_EXPAND:                                                        /* chevrons pointing away from each other */
        line(r, x + s * 0.25f, y + s * 0.4f, x + s * 0.5f, y + s * 0.15f, th, c); line(r, x + s * 0.5f, y + s * 0.15f, x + s * 0.75f, y + s * 0.4f, th, c);
        line(r, x + s * 0.25f, y + s * 0.6f, x + s * 0.5f, y + s * 0.85f, th, c); line(r, x + s * 0.5f, y + s * 0.85f, x + s * 0.75f, y + s * 0.6f, th, c);
        break;
    case EX_ICON_MORE: dot(r, x + s * 0.2f, y + s * 0.5f, th * 1.2f, c); dot(r, x + s * 0.5f, y + s * 0.5f, th * 1.2f, c); dot(r, x + s * 0.8f, y + s * 0.5f, th * 1.2f, c); break;
    case EX_ICON_PALETTE:                                                       /* a prompt: ">_" */
        line(r, x + s * 0.2f, y + s * 0.3f, x + s * 0.42f, y + s * 0.5f, th, c);
        line(r, x + s * 0.2f, y + s * 0.7f, x + s * 0.42f, y + s * 0.5f, th, c);
        line(r, x + s * 0.55f, y + s * 0.72f, x + s * 0.82f, y + s * 0.72f, th, c);
        break;
    case EX_ICON_GRAPH:                                                         /* three notes joined by links */
        line(r, x + s * 0.25f, y + s * 0.3f, x + s * 0.72f, y + s * 0.38f, th, c);
        line(r, x + s * 0.25f, y + s * 0.3f, x + s * 0.4f, y + s * 0.78f, th, c);
        line(r, x + s * 0.72f, y + s * 0.38f, x + s * 0.4f, y + s * 0.78f, th, c);
        dot(r, x + s * 0.25f, y + s * 0.3f, th * 1.8f, c); dot(r, x + s * 0.72f, y + s * 0.38f, th * 2.2f, c); dot(r, x + s * 0.4f, y + s * 0.78f, th * 1.6f, c);
        break;
    case EX_ICON_CANVAS:                                                        /* two cards and a connector */
        ex_stroke_round_rect(r, x + s * 0.1f, y + s * 0.15f, s * 0.38f, s * 0.3f, th, th, c);
        ex_stroke_round_rect(r, x + s * 0.52f, y + s * 0.55f, s * 0.38f, s * 0.3f, th, th, c);
        line(r, x + s * 0.3f, y + s * 0.45f, x + s * 0.3f, y + s * 0.7f, th, c);
        line(r, x + s * 0.3f, y + s * 0.7f, x + s * 0.52f, y + s * 0.7f, th, c);
        break;
    case EX_ICON_THEME: {                                                       /* a sun: light and dark */
        int k;
        dot(r, x + s * 0.5f, y + s * 0.5f, s * 0.2f, c);
        for (k = 0; k < 8; k++) {
            float a = (float)k * 0.785398f, ca = cosf(a), sa = sinf(a);
            line(r, x + s * (0.5f + 0.3f * ca), y + s * (0.5f + 0.3f * sa), x + s * (0.5f + 0.42f * ca), y + s * (0.5f + 0.42f * sa), th, c);
        }
        break;
    }
    case EX_ICON_SIDEBAR_LEFT: case EX_ICON_SIDEBAR_RIGHT: {                    /* a window with its side panel marked */
        int left = icon == EX_ICON_SIDEBAR_LEFT;
        ex_stroke_round_rect(r, x + s * 0.1f, y + s * 0.18f, s * 0.8f, s * 0.64f, th * 1.5f, th, c);
        ex_fill_rect(r, left ? x + s * 0.1f : x + s * 0.62f, y + s * 0.18f + th, s * 0.28f, s * 0.64f - 2 * th, c);
        break;
    }
    case EX_ICON_MODE:                                                          /* a pencil */
        line(r, x + s * 0.22f, y + s * 0.78f, x + s * 0.7f, y + s * 0.3f, th * 2.0f, c);
        ex_fill_triangle(r, x + s * 0.14f, y + s * 0.86f, x + s * 0.22f, y + s * 0.66f, x + s * 0.34f, y + s * 0.78f, c);
        line(r, x + s * 0.74f, y + s * 0.26f, x + s * 0.82f, y + s * 0.18f, th * 2.0f, c);
        break;
    case EX_ICON_TRASH:
        line(r, x + s * 0.2f, y + s * 0.24f, x + s * 0.8f, y + s * 0.24f, th, c);
        ex_fill_rect(r, x + s * 0.4f, y + s * 0.13f, s * 0.2f, th, c);
        ex_stroke_round_rect(r, x + s * 0.27f, y + s * 0.28f, s * 0.46f, s * 0.58f, th, th, c);
        line(r, x + s * 0.42f, y + s * 0.42f, x + s * 0.42f, y + s * 0.72f, th, c);
        line(r, x + s * 0.58f, y + s * 0.42f, x + s * 0.58f, y + s * 0.72f, th, c);
        break;
    case EX_ICON_COPY:
        ex_stroke_round_rect(r, x + s * 0.3f, y + s * 0.14f, s * 0.5f, s * 0.58f, th, th, c);
        ex_stroke_round_rect(r, x + s * 0.18f, y + s * 0.28f, s * 0.5f, s * 0.58f, th, th, c);
        break;
    case EX_ICON_EXTERNAL:                                                      /* an arrow leaving a corner */
        line(r, x + s * 0.28f, y + s * 0.72f, x + s * 0.74f, y + s * 0.26f, th, c);
        line(r, x + s * 0.4f, y + s * 0.26f, x + s * 0.74f, y + s * 0.26f, th, c);
        line(r, x + s * 0.74f, y + s * 0.26f, x + s * 0.74f, y + s * 0.6f, th, c);
        break;
    case EX_ICON_MOVE:                                                          /* a folder with an arrow */
        folder(r, x, y, s, th, c);
        line(r, x + s * 0.34f, y + s * 0.58f, x + s * 0.66f, y + s * 0.58f, th, c);
        line(r, x + s * 0.54f, y + s * 0.48f, x + s * 0.66f, y + s * 0.58f, th, c);
        line(r, x + s * 0.54f, y + s * 0.68f, x + s * 0.66f, y + s * 0.58f, th, c);
        break;
    case EX_ICON_GEAR: {                                                        /* a ring with eight teeth */
        int k;
        ring(r, x + s * 0.5f, y + s * 0.5f, s * 0.22f, th * 1.3f, c);
        for (k = 0; k < 8; k++) {
            float a = (float)k * 0.785398f, ca = cosf(a), sa = sinf(a);
            line(r, x + s * (0.5f + 0.3f * ca), y + s * (0.5f + 0.3f * sa), x + s * (0.5f + 0.4f * ca), y + s * (0.5f + 0.4f * sa), th * 1.8f, c);
        }
        break;
    }
    case EX_ICON_WAND:                                                          /* a wand with sparkles */
        line(r, x + s * 0.18f, y + s * 0.82f, x + s * 0.62f, y + s * 0.38f, th * 1.6f, c);
        plus(r, x + s * 0.72f, y + s * 0.28f, s * 0.14f, th, c);
        plus(r, x + s * 0.3f, y + s * 0.22f, s * 0.08f, th, c);
        plus(r, x + s * 0.82f, y + s * 0.7f, s * 0.08f, th, c);
        break;
    case EX_ICON_ARROW_LEFT: case EX_ICON_ARROW_RIGHT: {                        /* an arrow with a shaft */
        float d = icon == EX_ICON_ARROW_LEFT ? -1.0f : 1.0f, tipx = x + s * (0.5f + 0.34f * d), tailx = x + s * (0.5f - 0.34f * d);
        line(r, tailx, y + s * 0.5f, tipx, y + s * 0.5f, th * 1.4f, c);
        line(r, tipx, y + s * 0.5f, tipx - d * s * 0.2f, y + s * 0.3f, th * 1.4f, c);
        line(r, tipx, y + s * 0.5f, tipx - d * s * 0.2f, y + s * 0.7f, th * 1.4f, c);
        break;
    }
    case EX_ICON_BOOK:                                                          /* an open book: two pages */
        ex_stroke_round_rect(r, x + s * 0.12f, y + s * 0.24f, s * 0.38f, s * 0.52f, th * 0.8f, th, c);
        ex_stroke_round_rect(r, x + s * 0.5f, y + s * 0.24f, s * 0.38f, s * 0.52f, th * 0.8f, th, c);
        break;
    case EX_ICON_CLIPBOARD:
        ex_stroke_round_rect(r, x + s * 0.24f, y + s * 0.2f, s * 0.52f, s * 0.68f, th * 1.5f, th, c);
        ex_fill_round_rect(r, x + s * 0.38f, y + s * 0.12f, s * 0.24f, s * 0.16f, th, c);
        break;
    case EX_ICON_PLAY: ex_fill_triangle(r, x + s * 0.3f, y + s * 0.2f, x + s * 0.3f, y + s * 0.8f, x + s * 0.8f, y + s * 0.5f, c); break;
    case EX_ICON_PAUSE: ex_fill_rect(r, x + s * 0.26f, y + s * 0.2f, s * 0.18f, s * 0.6f, c); ex_fill_rect(r, x + s * 0.56f, y + s * 0.2f, s * 0.18f, s * 0.6f, c); break;
    case EX_ICON_VOLUME:
        ex_fill_rect(r, x + s * 0.16f, y + s * 0.38f, s * 0.16f, s * 0.24f, c);
        ex_fill_triangle(r, x + s * 0.32f, y + s * 0.38f, x + s * 0.32f, y + s * 0.62f, x + s * 0.54f, y + s * 0.78f, c);
        ex_fill_triangle(r, x + s * 0.32f, y + s * 0.38f, x + s * 0.54f, y + s * 0.22f, x + s * 0.54f, y + s * 0.78f, c);
        line(r, x + s * 0.66f, y + s * 0.36f, x + s * 0.74f, y + s * 0.5f, th, c); line(r, x + s * 0.74f, y + s * 0.5f, x + s * 0.66f, y + s * 0.64f, th, c);
        break;
    case EX_ICON_CHEVRON_RIGHT:
        line(r, x + s * 0.34f, y + s * 0.2f, x + s * 0.68f, y + s * 0.5f, th * 1.4f, c);
        line(r, x + s * 0.68f, y + s * 0.5f, x + s * 0.34f, y + s * 0.8f, th * 1.4f, c);
        break;
    case EX_ICON_CHEVRON_DOWN:
        line(r, x + s * 0.2f, y + s * 0.34f, x + s * 0.5f, y + s * 0.68f, th * 1.4f, c);
        line(r, x + s * 0.5f, y + s * 0.68f, x + s * 0.8f, y + s * 0.34f, th * 1.4f, c);
        break;
    default: break;
    }
}
