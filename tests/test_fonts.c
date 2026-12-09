/* fonts_live (W7, docs/formats.md *Fonts (W7)*): the three font settings and the text size change what is drawn, at once, in every part of the interface.
 *   - the library: a role's font is the built-in face by default, the face of a built-in family named for it, a face of the system font database when the name is
 *     found there (also when the database arrives after the name was set), and the built-in face of the role for a name nothing has; the lookup is kept (the same
 *     pointer, no new generation) and a change of a family makes the font library's generation grow;
 *   - the rules as plain functions (the size's limits and steps, which name a role is drawn in);
 *   - the next frame: a label's width follows the interface font (Clay's cache of measured text is dropped), an editor's caret moves with the text font, a code
 *     span's width with the monospace font (the cached line layouts and the wrap measures of the editor are made again), a reading view lays out again for a
 *     new font and for a new text size, and the interface's base size is brought into 8 to 48. Every check was seen to fail with its piece taken out. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "exhaust_editor.h"
#include "exhaust_fontdb.h"
#include "exhaust_render.h"
#include "exhaust_shell.h"
#include "exhaust_theme.h"
#include "exhaust_ui.h"
#include "reading_view.h"

static int failures;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

static float caret_x(ExEditor *e, ExRenderer *r) { float x, y, w, h; ex_editor_caret_rect(e, r, &x, &y, &w, &h); return x; }

/* One frame of an editor widget: layout, viewport, draw. */
static float ed_frame(ExUi *ui, ExRenderer *r, const ExTheme *th, ExWidget *ed, float w, float h) {
    ex_ui_layout(ui, ed, w, h);
    ex_editor_set_viewport(ed->editor, ed->x, ed->y, ed->w, ed->h);
    ex_renderer_clear(r, ex_theme_color(th, EX_COLOR_BACKGROUND));
    ex_editor_draw(ed->editor, r, th, 1, 1);
    return ex_editor_content_height(ed->editor, r);
}

int main(int argc, char **argv) {
    const char *fonts_dir = argc > 1 ? argv[1] : "tests/fonts";
    ExRenderer *r;
    ExFontLib *lib;
    ExTheme th;
    ExUi *ui;
    ExFont *ui_reg, *ui_bold, *ui_italic, *mono_reg, *mono_bold;
    unsigned long g0, g1;

    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    SDL_SetHint(SDL_HINT_RENDER_DRIVER, "software");
    r = ex_renderer_create("fonts", 900, 600);
    if (!r) return 1;
    lib = ex_renderer_fonts(r);
    ui_reg = ex_font_builtin(lib, EX_FONT_UI_REGULAR);
    ui_bold = ex_font_builtin(lib, EX_FONT_UI_BOLD);
    ui_italic = ex_font_builtin(lib, EX_FONT_UI_ITALIC);
    mono_reg = ex_font_builtin(lib, EX_FONT_MONO_REGULAR);
    mono_bold = ex_font_builtin(lib, EX_FONT_MONO_BOLD);

    /* ---- the library ---- */
    CHECK(ex_font_role(lib, EX_FONT_ROLE_INTERFACE, 0, 0) == ui_reg && ex_font_role(lib, EX_FONT_ROLE_TEXT, 0, 0) == ui_reg && ex_font_role(lib, EX_FONT_ROLE_MONO, 0, 0) == mono_reg);
    CHECK(ex_font_role(lib, EX_FONT_ROLE_TEXT, 1, 0) == ui_bold && ex_font_role(lib, EX_FONT_ROLE_TEXT, 0, 1) == ui_italic && ex_font_role(lib, EX_FONT_ROLE_MONO, 1, 0) == mono_bold);
    CHECK(strcmp(ex_fontlib_family(lib, EX_FONT_ROLE_TEXT), "") == 0 && ex_fontlib_family_known(lib, EX_FONT_ROLE_TEXT));
    CHECK(ex_font_role(NULL, EX_FONT_ROLE_TEXT, 0, 0) == NULL && ex_font_role(lib, EX_FONT_ROLE_COUNT, 0, 0) == NULL);

    g0 = ex_fontlib_generation(lib);
    ex_fontlib_set_family(lib, EX_FONT_ROLE_TEXT, EX_FONT_FAMILY_BUILTIN_MONO);          /* a built-in family for another role */
    CHECK(ex_fontlib_generation(lib) > g0);
    CHECK(ex_font_role(lib, EX_FONT_ROLE_TEXT, 0, 0) == mono_reg && ex_font_role(lib, EX_FONT_ROLE_TEXT, 1, 0) == mono_bold);
    CHECK(ex_font_role(lib, EX_FONT_ROLE_INTERFACE, 0, 0) == ui_reg && ex_font_role(lib, EX_FONT_ROLE_MONO, 0, 0) == mono_reg);       /* the other roles stay */
    g1 = ex_fontlib_generation(lib);
    ex_fontlib_set_family(lib, EX_FONT_ROLE_TEXT, "ATKINSON HYPERLEGIBLE MONO");           /* the same family in another case: nothing changes */
    ex_fontlib_set_family(lib, EX_FONT_ROLE_TEXT, "  Atkinson Hyperlegible Mono\t");
    CHECK(ex_fontlib_generation(lib) == g1);
    CHECK(strcmp(ex_fontlib_family(lib, EX_FONT_ROLE_TEXT), EX_FONT_FAMILY_BUILTIN_MONO) == 0);
    CHECK(ex_font_role(lib, EX_FONT_ROLE_TEXT, 0, 0) == ex_font_role(lib, EX_FONT_ROLE_TEXT, 0, 0) && ex_fontlib_generation(lib) == g1);   /* kept */
    ex_fontlib_set_family(lib, EX_FONT_ROLE_TEXT, "No Such Family 12345");                 /* a name nothing has: the built-in face of the role */
    CHECK(ex_fontlib_generation(lib) > g1);
    CHECK(ex_font_role(lib, EX_FONT_ROLE_TEXT, 0, 0) == ui_reg && !ex_fontlib_family_known(lib, EX_FONT_ROLE_TEXT));
    ex_fontlib_set_family(lib, EX_FONT_ROLE_MONO, "No Such Family 12345");
    CHECK(ex_font_role(lib, EX_FONT_ROLE_MONO, 0, 0) == mono_reg);                        /* mono keeps the monospace face */
    ex_fontlib_set_family(lib, EX_FONT_ROLE_MONO, NULL);
    ex_fontlib_set_family(lib, EX_FONT_ROLE_TEXT, NULL);                                  /* none: the built-in face again */
    CHECK(ex_font_role(lib, EX_FONT_ROLE_TEXT, 0, 0) == ui_reg && ex_fontlib_family_known(lib, EX_FONT_ROLE_TEXT));

    {   /* a family of the system font database; a name set before the database arrives is found when it does */
        const char *dirs[1];
        ExFontScanStats st;
        ExFontDb *db;
        char fam[200] = "";
        int i;
        ExFont *f, *fb;
        dirs[0] = fonts_dir;
        db = ex_fontdb_scan(dirs, 1, "", &st);
        CHECK(db != NULL && st.faces >= 4);
        for (i = 0; db && i < ex_fontdb_count(db); i++) {
            const ExFontEntry *e = ex_fontdb_entry(db, i);
            if (strstr(e->path, "Hebrew")) snprintf(fam, sizeof fam, "%s", e->family);
        }
        CHECK(fam[0] != 0);
        ex_fontlib_set_family(lib, EX_FONT_ROLE_TEXT, fam);
        CHECK(ex_font_role(lib, EX_FONT_ROLE_TEXT, 0, 0) == ui_reg && !ex_fontlib_family_known(lib, EX_FONT_ROLE_TEXT));        /* no database yet */
        g1 = ex_fontlib_generation(lib);
        ex_renderer_set_font_db(r, db);                                                    /* the scan finished */
        CHECK(ex_fontlib_generation(lib) > g1);
        CHECK(ex_fontlib_family_known(lib, EX_FONT_ROLE_TEXT));
        f = ex_font_role(lib, EX_FONT_ROLE_TEXT, 0, 0);
        CHECK(f != NULL && f != ui_reg && strcmp(ex_font_family(f), fam) == 0);
        fb = ex_font_role(lib, EX_FONT_ROLE_TEXT, 1, 0);
        {   /* ISSUES 118 b: a family with no bold or italic face gets them made by hand, so emphasis is not lost: the same family, a bold that is
             * wider and darker, an italic that leans (its ink starts further right at the top than at the bottom) */
            ExFont *fi = ex_font_role(lib, EX_FONT_ROLE_TEXT, 0, 1), *fbi = ex_font_role(lib, EX_FONT_ROLE_TEXT, 1, 1);
            uint32_t g = ex_font_glyph_index(f, 0x05DC);                                    /* lamed: tall */
            ExGlyphBitmap br, bb, bi;
            long ink_r = 0, ink_b = 0;
            int x, y, top_r = -1, bot_r = -1, top_i = -1, bot_i = -1;
            CHECK(fb != NULL && fb != f && fi != NULL && fi != f && fi != fb && fbi != NULL && fbi != fb && fbi != fi);
            CHECK(fb && strcmp(ex_font_family(fb), fam) == 0 && fi && strcmp(ex_font_family(fi), fam) == 0);
            CHECK(ex_font_role(lib, EX_FONT_ROLE_TEXT, 1, 0) == fb && ex_font_role(lib, EX_FONT_ROLE_TEXT, 0, 1) == fi);      /* kept */
            CHECK(g != 0);
            CHECK(ex_font_advance(fb, g, 48) > ex_font_advance(f, g, 48) + 1.5f && fabsf(ex_font_advance(fi, g, 48) - ex_font_advance(f, g, 48)) < 0.01f);
            if (g && ex_font_rasterize(f, g, 48, &br) == 0) {
                for (y = 0; y < br.height; y++) for (x = 0; x < br.width; x++) ink_r += br.coverage[y * br.pitch + x];
                for (x = 0; x < br.width && top_r < 0; x++) if (br.coverage[1 * br.pitch + x] > 128) top_r = x + br.left;
                for (x = 0; x < br.width && bot_r < 0; x++) if (br.coverage[(br.height - 2) * br.pitch + x] > 128) bot_r = x + br.left;
                if (ex_font_rasterize(fb, g, 48, &bb) == 0) { for (y = 0; y < bb.height; y++) for (x = 0; x < bb.width; x++) ink_b += bb.coverage[y * bb.pitch + x]; }
                CHECK(ink_b > ink_r * 11 / 10);
                if (ex_font_rasterize(fi, g, 48, &bi) == 0) {
                    for (x = 0; x < bi.width && top_i < 0; x++) if (bi.coverage[1 * bi.pitch + x] > 128) top_i = x + bi.left;
                    for (x = 0; x < bi.width && bot_i < 0; x++) if (bi.coverage[(bi.height - 2) * bi.pitch + x] > 128) bot_i = x + bi.left;
                }
                CHECK(top_i - bot_i > top_r - bot_r + 4);                                      /* the top moved right of the bottom */
            } else CHECK(0);
        }
        ex_fontlib_set_family(lib, EX_FONT_ROLE_INTERFACE, fam);
        CHECK(ex_font_role(lib, EX_FONT_ROLE_INTERFACE, 0, 0) == f);                        /* one font, however many roles name it */
        ex_fontlib_set_family(lib, EX_FONT_ROLE_INTERFACE, NULL);
        ex_fontlib_set_family(lib, EX_FONT_ROLE_TEXT, NULL);
        CHECK(ex_font_role(lib, EX_FONT_ROLE_TEXT, 0, 0) == ui_reg);
    }

    /* ---- the rules ---- */
    CHECK(ex_font_size_clamp(7) == 8 && ex_font_size_clamp(8) == 8 && ex_font_size_clamp(16) == 16 && ex_font_size_clamp(48) == 48 && ex_font_size_clamp(49) == 48 && ex_font_size_clamp(-3) == 8 && ex_font_size_clamp(100000) == 48);
    CHECK(ex_font_size_step(16, 1) == 17 && ex_font_size_step(16, -1) == 15 && ex_font_size_step(48, 1) == 48 && ex_font_size_step(8, -1) == 8 && ex_font_size_step(16, 0) == 16 && ex_font_size_step(60, 0) == 48);
    CHECK(strcmp(ex_font_family_choose("Mine", 1, "Theme's", "Default"), "Mine") == 0);        /* written: the setting wins over a theme */
    CHECK(strcmp(ex_font_family_choose("Default", 0, "Theme's", "Default"), "Theme's") == 0);  /* not written: the theme's token */
    CHECK(strcmp(ex_font_family_choose("", 1, "Theme's", "Default"), "Theme's") == 0);         /* written but empty counts as not written */
    CHECK(strcmp(ex_font_family_choose("Default", 0, NULL, "Default"), "Default") == 0);         /* no theme token: the default */
    CHECK(strcmp(ex_font_family_choose("Default", 0, "", "Default"), "Default") == 0);
    CHECK(strcmp(ex_font_family_choose(NULL, 1, NULL, "Default"), "Default") == 0);

    /* ---- the next frame ---- */
    ex_theme_init_builtin(&th, EX_THEME_DARK);
    ui = ex_ui_create(r, &th, 16.0f);
    CHECK(ui != NULL);
    {   /* a label: its width is Clay's measure of its text, which Clay keeps by text, size and font id until it is told the fonts changed */
        ExWidget *root = ex_widget_box(ui, 1, "root"), *label;
        float w0, w1, w2, expect;
        const char *text = "illicit millimeter";
        root->width = ex_size_grow(); root->height = ex_size_grow();
        label = ex_widget_label(ui, text);
        ex_widget_add(root, label);
        ex_ui_layout(ui, root, 900, 600);
        w0 = label->w;
        CHECK(w0 > 20.0f && fabsf(w0 - ex_text_measure(r, ui_reg, 16.0f, text, strlen(text))) < 3.0f);
        ex_fontlib_set_family(lib, EX_FONT_ROLE_INTERFACE, EX_FONT_FAMILY_BUILTIN_MONO);
        ex_ui_fonts_changed(ui);
        ex_ui_layout(ui, root, 900, 600);
        w1 = label->w;
        expect = ex_text_measure(r, mono_reg, 16.0f, text, strlen(text));
        if (!(w1 > w0 + 30.0f && fabsf(w1 - expect) < 3.0f)) fprintf(stderr, "label: %.1f before, %.1f after, the monospace face measures %.1f\n", w0, w1, expect);
        CHECK(w1 > w0 + 30.0f && fabsf(w1 - expect) < 3.0f);
        ex_ui_set_base_size(ui, 24.0f);                                                    /* the size: the same text, one and a half times as wide */
        CHECK(fabsf(ex_ui_base_size(ui) - 24.0f) < 0.01f);
        ex_ui_layout(ui, root, 900, 600);
        w2 = label->w;
        CHECK(w2 > w1 * 1.4f && w2 < w1 * 1.6f);
        ex_ui_set_base_size(ui, 100.0f);
        CHECK(ex_ui_base_size(ui) == 48.0f);                                              /* brought into 8 to 48 */
        ex_ui_set_base_size(ui, 1.0f);
        CHECK(ex_ui_base_size(ui) == 8.0f);
        ex_ui_set_base_size(ui, 16.0f);
        ex_fontlib_set_family(lib, EX_FONT_ROLE_INTERFACE, NULL);
        ex_ui_fonts_changed(ui);
        ex_ui_layout(ui, root, 900, 600);
        CHECK(fabsf(label->w - w0) < 0.6f);                                                /* back where it was */
        ex_ui_release(ui, root);
        ex_widget_free(root);
    }
    {   /* an editor: the caret moves with the text font */
        static const char *T = "iiiiiiiiiiiiiiiiiiii";
        ExDoc *d = ex_doc_create(T, strlen(T));
        ExWidget *ed = ex_widget_editor(ui, d, "note");
        float x0, x1, x2;
        ex_editor_set_mode(ed->editor, EX_EDITOR_LIVE);
        ex_editor_set_wrap(ed->editor, 1);
        ex_doc_set_caret(d, strlen(T));
        ed_frame(ui, r, &th, ed, 900, 300);
        x0 = caret_x(ed->editor, r);
        ex_fontlib_set_family(lib, EX_FONT_ROLE_TEXT, EX_FONT_FAMILY_BUILTIN_MONO);
        ed_frame(ui, r, &th, ed, 900, 300);
        x1 = caret_x(ed->editor, r);
        if (!(x1 > x0 + 50.0f)) fprintf(stderr, "editor: the caret is at %.1f with the proportional text font and %.1f with the monospace one\n", x0, x1);
        CHECK(x1 > x0 + 50.0f);
        ex_ui_set_base_size(ui, 24.0f);
        ed_frame(ui, r, &th, ed, 900, 300);
        x2 = caret_x(ed->editor, r);
        CHECK(x2 > x1 + 40.0f);                                                            /* a larger size: the same text goes further right */
        ex_ui_set_base_size(ui, 16.0f);
        ex_fontlib_set_family(lib, EX_FONT_ROLE_TEXT, NULL);
        ed_frame(ui, r, &th, ed, 900, 300);
        CHECK(fabsf(caret_x(ed->editor, r) - x0) < 0.6f);
        ex_ui_release(ui, ed);
        ex_widget_free(ed);
        ex_doc_free(d);
    }
    {   /* code in an editor: the monospace role. The line layouts are cached by the font generation, and the rows of a wrapped line are measured for it */
        char *T = malloc(2000);
        ExDoc *d;
        ExWidget *ed;
        float x0, x1, h0, h1, h2;
        size_t i, n = 0;
        T[n++] = '`';
        for (i = 0; i < 80; i++) { memcpy(T + n, "iiii ", 5); n += 5; }
        T[n++] = '`'; T[n] = 0;
        d = ex_doc_create(T, n);
        ed = ex_widget_editor(ui, d, "code");
        ex_editor_set_mode(ed->editor, EX_EDITOR_LIVE);
        ex_editor_set_wrap(ed->editor, 1);
        ex_doc_set_caret(d, 0);
        h0 = ed_frame(ui, r, &th, ed, 500, 300);
        ex_doc_set_caret(d, 5);
        ed_frame(ui, r, &th, ed, 500, 300);
        x0 = caret_x(ed->editor, r);
        ex_fontlib_set_family(lib, EX_FONT_ROLE_MONO, EX_FONT_FAMILY_BUILTIN_UI);          /* code in the proportional face: narrower, so fewer rows */
        h1 = ed_frame(ui, r, &th, ed, 500, 300);
        x1 = caret_x(ed->editor, r);
        if (!(x1 < x0 - 8.0f && h1 < h0 - 10.0f)) fprintf(stderr, "code: caret %.1f -> %.1f, height %.1f -> %.1f\n", x0, x1, h0, h1);
        CHECK(x1 < x0 - 8.0f);
        CHECK(h1 < h0 - 10.0f);
        ex_fontlib_set_family(lib, EX_FONT_ROLE_MONO, NULL);
        h2 = ed_frame(ui, r, &th, ed, 500, 300);
        CHECK(fabsf(h2 - h0) < 1.0f && fabsf(caret_x(ed->editor, r) - x0) < 0.6f);
        ex_ui_release(ui, ed);
        ex_widget_free(ed);
        ex_doc_free(d);
        free(T);
    }
    {   /* a reading view lays out again for another font and another size, though its text and width did not change */
        static const char *P = "illicit millimeter willow villain lilliput illicit millimeter willow villain lilliput illicit millimeter willow villain lilliput illicit millimeter willow villain lilliput";
        char code[800];
        ExReadingView *v = ex_readingview_create(P, strlen(P)), *c;
        float h0, h1, h2, h3, k0, k1;
        size_t i, n = 0;
        h0 = ex_readingview_measure(v, r, 360.0f, 16.0f);
        ex_fontlib_set_family(lib, EX_FONT_ROLE_TEXT, EX_FONT_FAMILY_BUILTIN_MONO);
        h1 = ex_readingview_measure(v, r, 360.0f, 16.0f);
        if (!(h1 > h0 + 20.0f)) fprintf(stderr, "reading view: %.1f before, %.1f with the monospace text font\n", h0, h1);
        CHECK(h1 > h0 + 20.0f);
        ex_fontlib_set_family(lib, EX_FONT_ROLE_TEXT, NULL);
        h2 = ex_readingview_measure(v, r, 360.0f, 16.0f);
        CHECK(fabsf(h2 - h0) < 0.6f);
        h3 = ex_readingview_measure(v, r, 360.0f, 24.0f);
        CHECK(h3 > h0 + 20.0f);                                                            /* a larger size, the same width: more rows */
        CHECK(fabsf(ex_readingview_measure(v, r, 360.0f, 16.0f) - h0) < 0.6f);
        ex_readingview_free(v);
        code[n++] = '`';
        for (i = 0; i < 60; i++) { memcpy(code + n, "iiii ", 5); n += 5; }
        code[n++] = '`'; code[n] = 0;
        c = ex_readingview_create(code, n);
        k0 = ex_readingview_measure(c, r, 360.0f, 16.0f);
        ex_fontlib_set_family(lib, EX_FONT_ROLE_MONO, EX_FONT_FAMILY_BUILTIN_UI);
        k1 = ex_readingview_measure(c, r, 360.0f, 16.0f);
        if (!(k1 < k0 - 10.0f)) fprintf(stderr, "reading view code: %.1f before, %.1f with a proportional face\n", k0, k1);
        CHECK(k1 < k0 - 10.0f);
        ex_fontlib_set_family(lib, EX_FONT_ROLE_MONO, NULL);
        ex_readingview_free(c);
    }
    ex_ui_free(ui);
    ex_renderer_destroy(r);
    ex_theme_free(&th);
    if (failures) { fprintf(stderr, "%d check(s) failed\n", failures); return 1; }
    printf("fonts_live: ok\n");
    return 0;
}
