/* Styles of a diagram (2026-12-07): the colors and lines that `style`, `classDef`, `class`, `:::` and `linkStyle` give, as Mermaid reads them. A color the
 * text gives is the user's own content (like the text of a note), so it is drawn as written; everything the text does not set keeps the theme's colors. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "diagram_internal.h"

/* the CSS color names (CSS Color Module Level 4), as 0xRRGGBB */
static const struct { const char *name; unsigned rgb; } css_names[] = {
    {"aliceblue", 0xf0f8ffU}, {"antiquewhite", 0xfaebd7U}, {"aqua", 0x00ffffU}, {"aquamarine", 0x7fffd4U},
    {"azure", 0xf0ffffU}, {"beige", 0xf5f5dcU}, {"bisque", 0xffe4c4U}, {"black", 0x000000U},
    {"blanchedalmond", 0xffebcdU}, {"blue", 0x0000ffU}, {"blueviolet", 0x8a2be2U}, {"brown", 0xa52a2aU},
    {"burlywood", 0xdeb887U}, {"cadetblue", 0x5f9ea0U}, {"chartreuse", 0x7fff00U}, {"chocolate", 0xd2691eU},
    {"coral", 0xff7f50U}, {"cornflowerblue", 0x6495edU}, {"cornsilk", 0xfff8dcU}, {"crimson", 0xdc143cU},
    {"cyan", 0x00ffffU}, {"darkblue", 0x00008bU}, {"darkcyan", 0x008b8bU}, {"darkgoldenrod", 0xb8860bU},
    {"darkgray", 0xa9a9a9U}, {"darkgreen", 0x006400U}, {"darkgrey", 0xa9a9a9U}, {"darkkhaki", 0xbdb76bU},
    {"darkmagenta", 0x8b008bU}, {"darkolivegreen", 0x556b2fU}, {"darkorange", 0xff8c00U}, {"darkorchid", 0x9932ccU},
    {"darkred", 0x8b0000U}, {"darksalmon", 0xe9967aU}, {"darkseagreen", 0x8fbc8fU}, {"darkslateblue", 0x483d8bU},
    {"darkslategray", 0x2f4f4fU}, {"darkslategrey", 0x2f4f4fU}, {"darkturquoise", 0x00ced1U}, {"darkviolet", 0x9400d3U},
    {"deeppink", 0xff1493U}, {"deepskyblue", 0x00bfffU}, {"dimgray", 0x696969U}, {"dimgrey", 0x696969U},
    {"dodgerblue", 0x1e90ffU}, {"firebrick", 0xb22222U}, {"floralwhite", 0xfffaf0U}, {"forestgreen", 0x228b22U},
    {"fuchsia", 0xff00ffU}, {"gainsboro", 0xdcdcdcU}, {"ghostwhite", 0xf8f8ffU}, {"gold", 0xffd700U},
    {"goldenrod", 0xdaa520U}, {"gray", 0x808080U}, {"green", 0x008000U}, {"greenyellow", 0xadff2fU},
    {"grey", 0x808080U}, {"honeydew", 0xf0fff0U}, {"hotpink", 0xff69b4U}, {"indianred", 0xcd5c5cU},
    {"indigo", 0x4b0082U}, {"ivory", 0xfffff0U}, {"khaki", 0xf0e68cU}, {"lavender", 0xe6e6faU},
    {"lavenderblush", 0xfff0f5U}, {"lawngreen", 0x7cfc00U}, {"lemonchiffon", 0xfffacdU}, {"lightblue", 0xadd8e6U},
    {"lightcoral", 0xf08080U}, {"lightcyan", 0xe0ffffU}, {"lightgoldenrodyellow", 0xfafad2U}, {"lightgray", 0xd3d3d3U},
    {"lightgreen", 0x90ee90U}, {"lightgrey", 0xd3d3d3U}, {"lightpink", 0xffb6c1U}, {"lightsalmon", 0xffa07aU},
    {"lightseagreen", 0x20b2aaU}, {"lightskyblue", 0x87cefaU}, {"lightslategray", 0x778899U}, {"lightslategrey", 0x778899U},
    {"lightsteelblue", 0xb0c4deU}, {"lightyellow", 0xffffe0U}, {"lime", 0x00ff00U}, {"limegreen", 0x32cd32U},
    {"linen", 0xfaf0e6U}, {"magenta", 0xff00ffU}, {"maroon", 0x800000U}, {"mediumaquamarine", 0x66cdaaU},
    {"mediumblue", 0x0000cdU}, {"mediumorchid", 0xba55d3U}, {"mediumpurple", 0x9370dbU}, {"mediumseagreen", 0x3cb371U},
    {"mediumslateblue", 0x7b68eeU}, {"mediumspringgreen", 0x00fa9aU}, {"mediumturquoise", 0x48d1ccU}, {"mediumvioletred", 0xc71585U},
    {"midnightblue", 0x191970U}, {"mintcream", 0xf5fffaU}, {"mistyrose", 0xffe4e1U}, {"moccasin", 0xffe4b5U},
    {"navajowhite", 0xffdeadU}, {"navy", 0x000080U}, {"oldlace", 0xfdf5e6U}, {"olive", 0x808000U},
    {"olivedrab", 0x6b8e23U}, {"orange", 0xffa500U}, {"orangered", 0xff4500U}, {"orchid", 0xda70d6U},
    {"palegoldenrod", 0xeee8aaU}, {"palegreen", 0x98fb98U}, {"paleturquoise", 0xafeeeeU}, {"palevioletred", 0xdb7093U},
    {"papayawhip", 0xffefd5U}, {"peachpuff", 0xffdab9U}, {"peru", 0xcd853fU}, {"pink", 0xffc0cbU},
    {"plum", 0xdda0ddU}, {"powderblue", 0xb0e0e6U}, {"purple", 0x800080U}, {"rebeccapurple", 0x663399U},
    {"red", 0xff0000U}, {"rosybrown", 0xbc8f8fU}, {"royalblue", 0x4169e1U}, {"saddlebrown", 0x8b4513U},
    {"salmon", 0xfa8072U}, {"sandybrown", 0xf4a460U}, {"seagreen", 0x2e8b57U}, {"seashell", 0xfff5eeU},
    {"sienna", 0xa0522dU}, {"silver", 0xc0c0c0U}, {"skyblue", 0x87ceebU}, {"slateblue", 0x6a5acdU},
    {"slategray", 0x708090U}, {"slategrey", 0x708090U}, {"snow", 0xfffafaU}, {"springgreen", 0x00ff7fU},
    {"steelblue", 0x4682b4U}, {"tan", 0xd2b48cU}, {"teal", 0x008080U}, {"thistle", 0xd8bfd8U},
    {"tomato", 0xff6347U}, {"turquoise", 0x40e0d0U}, {"violet", 0xee82eeU}, {"wheat", 0xf5deb3U},
    {"white", 0xffffffU}, {"whitesmoke", 0xf5f5f5U}, {"yellow", 0xffff00U}, {"yellowgreen", 0x9acd32U}
};

static int hexv(char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }

static int lower_eq(const char *s, size_t n, const char *w) {
    size_t i;
    if (strlen(w) != n) return 0;
    for (i = 0; i < n; i++) { char c = s[i]; if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a'); if (c != w[i]) return 0; }
    return 1;
}

/* up to 4 numbers inside `name( ... )`, separated by commas, spaces or a slash; a number may end in % (of 255 for rgb, of 1 for the alpha) */
static int func_args(const char *s, size_t n, double *v, int *pct, int most) {
    size_t p = 0;
    int k = 0;
    while (p < n && s[p] != '(') p++;
    if (p >= n) return 0;
    p++;
    while (p < n && s[p] != ')' && k < most) {
        char buf[32], *e;
        size_t q;
        while (p < n && (s[p] == ' ' || s[p] == ',' || s[p] == '/')) p++;
        q = p;
        while (q < n && s[q] != ' ' && s[q] != ',' && s[q] != '/' && s[q] != ')' && q - p < sizeof buf - 1) q++;
        if (q == p) break;
        memcpy(buf, s + p, q - p); buf[q - p] = 0;
        v[k] = strtod(buf, &e);
        if (e == buf) return 0;
        pct[k] = *e == '%';
        k++;
        p = q;
    }
    return k;
}

static unsigned clamp255(double v) { return v < 0 ? 0u : v > 255 ? 255u : (unsigned)(v + 0.5); }

static double hue2rgb(double p, double q, double t) {
    if (t < 0) t += 1;
    if (t > 1) t -= 1;
    if (t < 1.0 / 6) return p + (q - p) * 6 * t;
    if (t < 0.5) return q;
    if (t < 2.0 / 3) return p + (q - p) * (2.0 / 3 - t) * 6;
    return p;
}

int dg_parse_color(const char *s, size_t n, uint32_t *rgba) {
    size_t i;
    while (n && (*s == ' ' || *s == '\t')) { s++; n--; }
    while (n && (s[n - 1] == ' ' || s[n - 1] == '\t' || s[n - 1] == ';')) n--;
    if (n >= 10 && !strncmp(s + n - 10, "!important", 10)) { n -= 10; while (n && s[n - 1] == ' ') n--; }
    if (!n) return 0;
    if (s[0] == '#') {
        int h[8];
        if (n > 9) return 0;
        for (i = 1; i < n; i++) if ((h[i - 1] = hexv(s[i])) < 0) return 0;
        if (n == 4 || n == 5) {   /* #rgb, #rgba */
            *rgba = ((uint32_t)(h[0] * 17) << 24) | ((uint32_t)(h[1] * 17) << 16) | ((uint32_t)(h[2] * 17) << 8) | (n == 5 ? (uint32_t)(h[3] * 17) : 255u);
            return 1;
        }
        if (n == 7 || n == 9) {
            *rgba = ((uint32_t)(h[0] * 16 + h[1]) << 24) | ((uint32_t)(h[2] * 16 + h[3]) << 16) | ((uint32_t)(h[4] * 16 + h[5]) << 8) | (n == 9 ? (uint32_t)(h[6] * 16 + h[7]) : 255u);
            return 1;
        }
        return 0;
    }
    if (n > 4 && (lower_eq(s, 4, "rgb(") || lower_eq(s, 5, "rgba("))) {
        double v[4] = { 0, 0, 0, 1 };
        int pct[4] = { 0, 0, 0, 0 }, k = func_args(s, n, v, pct, 4), j;
        if (k < 3) return 0;
        for (j = 0; j < 3; j++) if (pct[j]) v[j] = v[j] * 2.55;
        if (k == 4) v[3] = pct[3] ? v[3] / 100.0 : v[3];
        *rgba = (clamp255(v[0]) << 24) | (clamp255(v[1]) << 16) | (clamp255(v[2]) << 8) | clamp255(v[3] * 255.0);
        return 1;
    }
    if (n > 4 && (lower_eq(s, 4, "hsl(") || lower_eq(s, 5, "hsla("))) {
        double v[4] = { 0, 0, 0, 1 }, h, sat, l, q, p, r, g, b;
        int pct[4] = { 0, 0, 0, 0 }, k = func_args(s, n, v, pct, 4);
        if (k < 3) return 0;
        h = fmod(v[0], 360.0) / 360.0; if (h < 0) h += 1; sat = v[1] / 100.0; l = v[2] / 100.0;
        sat = sat < 0 ? 0 : sat > 1 ? 1 : sat;
        l = l < 0 ? 0 : l > 1 ? 1 : l;
        if (k == 4) v[3] = pct[3] ? v[3] / 100.0 : v[3];
        if (sat == 0) r = g = b = l;
        else { q = l < 0.5 ? l * (1 + sat) : l + sat - l * sat; p = 2 * l - q; r = hue2rgb(p, q, h + 1.0 / 3); g = hue2rgb(p, q, h); b = hue2rgb(p, q, h - 1.0 / 3); }
        *rgba = (clamp255(r * 255) << 24) | (clamp255(g * 255) << 16) | (clamp255(b * 255) << 8) | clamp255(v[3] * 255.0);
        return 1;
    }
    if (lower_eq(s, n, "transparent") || lower_eq(s, n, "none")) { *rgba = 0; return 1; }
    for (i = 0; i < sizeof css_names / sizeof css_names[0]; i++)
        if (lower_eq(s, n, css_names[i].name)) { *rgba = ((uint32_t)css_names[i].rgb << 8) | 255u; return 1; }
    return 0;
}

void dg_style_parse(const char *s, size_t n, DgStyle *st) {
    size_t p = 0;
    while (p < n) {
        size_t k0, k1, v0, v1;
        int depth = 0;
        while (p < n && (s[p] == ' ' || s[p] == ',' || s[p] == ';' || s[p] == '\t')) p++;
        k0 = p;
        while (p < n && s[p] != ':' && s[p] != ',' && s[p] != ';') p++;
        k1 = p;
        while (k1 > k0 && s[k1 - 1] == ' ') k1--;
        if (p >= n || s[p] != ':') continue;
        p++;
        v0 = p;
        while (p < n && (depth > 0 || (s[p] != ',' && s[p] != ';'))) { if (s[p] == '(') depth++; else if (s[p] == ')') depth--; p++; }
        v1 = p;
        while (v0 < v1 && s[v0] == ' ') v0++;
        while (v1 > v0 && (s[v1 - 1] == ' ')) v1--;
        if (lower_eq(s + k0, k1 - k0, "fill") || lower_eq(s + k0, k1 - k0, "background") || lower_eq(s + k0, k1 - k0, "background-color")) { if (dg_parse_color(s + v0, v1 - v0, &st->fill)) st->has |= DGS_FILL; }
        else if (lower_eq(s + k0, k1 - k0, "stroke") || lower_eq(s + k0, k1 - k0, "border-color")) { if (dg_parse_color(s + v0, v1 - v0, &st->stroke)) st->has |= DGS_STROKE; }
        else if (lower_eq(s + k0, k1 - k0, "color")) { if (dg_parse_color(s + v0, v1 - v0, &st->color)) st->has |= DGS_COLOR; }
        else if (lower_eq(s + k0, k1 - k0, "stroke-width")) { char b[24]; size_t l = v1 - v0 < sizeof b - 1 ? v1 - v0 : sizeof b - 1; memcpy(b, s + v0, l); b[l] = 0; st->width = (float)strtod(b, NULL); if (st->width >= 0) st->has |= DGS_WIDTH; }
        else if (lower_eq(s + k0, k1 - k0, "stroke-dasharray")) { char b[24]; size_t l = v1 - v0 < sizeof b - 1 ? v1 - v0 : sizeof b - 1; double on; memcpy(b, s + v0, l); b[l] = 0; on = strtod(b, NULL); st->dash = on <= 0 ? 0 : on <= 3 ? 2 : 1; st->has |= DGS_DASH; }
        else if (lower_eq(s + k0, k1 - k0, "font-weight")) { st->bold = lower_eq(s + v0, v1 - v0, "bold") || lower_eq(s + v0, v1 - v0, "bolder") || (v1 > v0 && s[v0] >= '6' && s[v0] <= '9'); st->has |= DGS_BOLD; }
    }
}

void dg_style_merge(DgStyle *into, const DgStyle *from) {
    if (!from) return;
    if (from->has & DGS_FILL) into->fill = from->fill;
    if (from->has & DGS_STROKE) into->stroke = from->stroke;
    if (from->has & DGS_COLOR) into->color = from->color;
    if (from->has & DGS_WIDTH) into->width = from->width;
    if (from->has & DGS_DASH) into->dash = from->dash;
    if (from->has & DGS_BOLD) into->bold = from->bold;
    into->has |= from->has;
}

int dg_color_role(ExDiagram *d, uint32_t rgba) {
    int i;
    if ((rgba & 255u) == 0) return EXD_C_NONE;
    for (i = 0; i < d->ncustom; i++) if (d->custom[i] == rgba) return EXD_C_CUSTOM + i;
    if (d->ncustom >= EXD_MAX_CUSTOM) return EXD_C_CUSTOM + EXD_MAX_CUSTOM - 1;   /* past the limit the last color is reused */
    d->custom[d->ncustom] = rgba;
    return EXD_C_CUSTOM + d->ncustom++;
}

int ex_diagram_custom_color(const ExDiagram *d, int role, uint32_t *rgba) {
    if (!d || role < EXD_C_CUSTOM || role - EXD_C_CUSTOM >= d->ncustom) return 0;
    *rgba = d->custom[role - EXD_C_CUSTOM];
    return 1;
}

void dg_style_box(ExDiagram *d, ExDItem *box, ExDItem *text, const DgStyle *st) {
    if (!st || !st->has) return;
    if (box) {
        if (st->has & DGS_FILL) box->fill = (uint8_t)dg_color_role(d, st->fill);
        if (st->has & DGS_STROKE) box->stroke = (uint8_t)dg_color_role(d, st->stroke);
        if (st->has & DGS_WIDTH) { box->width = st->width / 16.0f; if (st->width <= 0) box->stroke = EXD_C_NONE; }
        if (st->has & DGS_DASH) box->dash = (uint8_t)st->dash;
    }
    if (text) {
        if (st->has & DGS_COLOR) { int r = dg_color_role(d, st->color); text->stroke = (uint8_t)(r == EXD_C_NONE ? EXD_C_TEXT : r); }
        else if ((st->has & DGS_FILL) && box && box->fill >= EXD_C_CUSTOM) { text->stroke = EXD_C_BEST; text->fill = box->fill; }   /* readable on the color given */
        if (st->has & DGS_BOLD) text->bold = (uint8_t)((text->bold & ~EXD_TEXT_BOLD) | (st->bold ? EXD_TEXT_BOLD : 0));
    }
}

void dg_style_line(ExDiagram *d, ExDItem *line, const DgStyle *st) {
    if (!st || !st->has || !line) return;
    if (st->has & DGS_STROKE) { int r = dg_color_role(d, st->stroke); if (r != EXD_C_NONE) line->stroke = (uint8_t)r; }
    if (st->has & DGS_WIDTH) line->width = st->width / 16.0f;
    if (st->has & DGS_DASH) line->dash = (uint8_t)st->dash;
}

void dg_classdef(DgClasses *c, const char *s, size_t n) {
    size_t p = 0, e;
    DgStyle st;
    while (p < n && s[p] == ' ') p++;
    e = p;
    while (e < n && s[e] != ' ' && s[e] != '\t') e++;
    memset(&st, 0, sizeof st);
    dg_style_parse(s + e, n - e, &st);
    while (p < e) {   /* `classDef a,b fill:...` defines both */
        size_t q = p;
        int i, found = -1;
        while (q < e && s[q] != ',') q++;
        if (q > p) {
            for (i = 0; i < c->n; i++) if (strlen(c->name[i]) == q - p && !memcmp(c->name[i], s + p, q - p)) found = i;
            if (found >= 0) dg_style_merge(&c->st[found], &st);
            else if (c->n < 200) {
                char **nn = realloc(c->name, (size_t)(c->n + 1) * sizeof *nn);
                DgStyle *ns;
                if (!nn) return;
                c->name = nn;
                ns = realloc(c->st, (size_t)(c->n + 1) * sizeof *ns);
                if (!ns) return;
                c->st = ns;
                c->name[c->n] = dg_strndup(s + p, q - p);
                c->st[c->n] = st;
                if (c->name[c->n]) c->n++;
            }
        }
        p = q + 1;
    }
}

const DgStyle *dg_class_get(const DgClasses *c, const char *name, size_t n) {
    int i;
    for (i = 0; i < c->n; i++) if (strlen(c->name[i]) == n && !memcmp(c->name[i], name, n)) return &c->st[i];
    return NULL;
}

void dg_classes_free(DgClasses *c) {
    int i;
    for (i = 0; i < c->n; i++) free(c->name[i]);
    free(c->name); free(c->st);
    memset(c, 0, sizeof *c);
}

DgStyle dg_style_of(const DgClasses *c, const char *classes, const DgStyle *own) {
    DgStyle st;
    memset(&st, 0, sizeof st);
    if (c) dg_style_merge(&st, dg_class_get(c, "default", 7));
    if (c && classes) {
        const char *p = classes;
        while (*p) {
            const char *e;
            while (*p == ' ' || *p == ',') p++;
            e = p;
            while (*e && *e != ' ' && *e != ',') e++;
            if (e > p) dg_style_merge(&st, dg_class_get(c, p, (size_t)(e - p)));
            p = e;
        }
    }
    if (own) dg_style_merge(&st, own);
    return st;
}

void dg_add_classes(char **list, const char *s, size_t n) {
    size_t have = *list ? strlen(*list) : 0;
    char *t = realloc(*list, have + n + 2);
    size_t i, o = have;
    if (!t) return;
    if (o) t[o++] = ' ';
    for (i = 0; i < n; i++) t[o++] = s[i] == ',' ? ' ' : s[i];
    t[o] = 0;
    *list = t;
}
