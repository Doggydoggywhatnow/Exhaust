/* shaping: grapheme clusters (against Unicode's own GraphemeBreakTest.txt),
 * bidi order, font fallback and glyph runs for Latin, Arabic, Hebrew, CJK,
 * emoji and combining marks, and the font scan. Usage: test_shaping <unicode-dir> <test-fonts-dir> */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "exhaust_fontdb.h"
#include "exhaust_platform.h"
#include "exhaust_shape.h"

static int failures;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

/* ---- grapheme clusters: every line of GraphemeBreakTest.txt ---- */

static int test_grapheme_file(const char *dir) {
    char path[1024];
    size_t len = 0;
    char *data, *line, *next;
    int cases = 0;
    snprintf(path, sizeof path, "%s/GraphemeBreakTest.txt", dir);
    data = ex_platform_read_file(path, &len);
    if (!data) { fprintf(stderr, "cannot read %s\n", path); failures++; return 0; }
    for (line = data; *line; line = next) {
        char text[512];
        size_t tl = 0, expect[64], ne = 0, got[64], ng = 0, pos;
        char *p;
        next = strchr(line, '\n');
        if (next) *next++ = 0; else next = line + strlen(line);
        if (*line == '#' || !*line) continue;
        if ((p = strchr(line, '#'))) *p = 0;
        for (p = line; *p;) {
            if ((unsigned char)p[0] == 0xC3 && (unsigned char)p[1] == 0xB7) { expect[ne++] = tl; p += 2; }       /* ÷ break */
            else if ((unsigned char)p[0] == 0xC3 && (unsigned char)p[1] == 0x97) p += 2;                          /* × no break */
            else if (*p == ' ') p++;
            else {
                char *end;
                unsigned long cp = strtoul(p, &end, 16);
                if (end == p) { p++; continue; }
                tl += (size_t)ex_utf8_encode((uint32_t)cp, text + tl);
                p = end;
            }
        }
        /* expect[0] is the start of text and the last entry is the end */
        for (pos = 0; pos < tl;) {
            pos = ex_grapheme_next(text, tl, pos);
            got[ng++] = pos;
        }
        {
            size_t k, ok = (ne >= 2 && ng == ne - 1);
            for (k = 1; ok && k < ne; k++) ok = got[k - 1] == expect[k];
            if (!ok) { fprintf(stderr, "grapheme mismatch: %.100s\n", line); failures++; }
        }
        cases++;
    }
    free(data);
    fprintf(stderr, "grapheme cases: %d\n", cases);
    CHECK(cases > 700);
    return cases;
}

/* ---- helpers ---- */

static ExShaped shape(ExFontLib *lib, ExFont *f, int px, const char *s) {
    ExShaped sh;
    CHECK(ex_shape(lib, f, px, s, strlen(s), &sh) == 0);
    return sh;
}

static int run_has_family(const ExShaped *sh, size_t i, const char *family) {
    return i < sh->nruns && strcmp(ex_font_family(sh->runs[i].font), family) == 0;
}

/* ---- caret geometry against the plain scan it replaced: the spans are kept with the line and searched (the editor asks many times a frame) ---- */

typedef struct RSpan { uint32_t cluster; float x0, x1; int rtl; } RSpan;
static size_t ref_spans(const ExShaped *s, RSpan *sp) {
    size_t i, n = 0, g;
    float pen = 0.0f;
    for (g = 0; g < s->nglyphs; g++) {
        const ExGlyph *gl = &s->glyphs[g];
        int rtl = (s->runs[gl->run].level & 1) != 0;
        float x0 = pen, x1 = pen + gl->advance;
        for (i = n; i-- > 0 && i + 3 > n;)
            if (sp[i].cluster == gl->cluster && sp[i].rtl == rtl) { if (x0 < sp[i].x0) sp[i].x0 = x0; if (x1 > sp[i].x1) sp[i].x1 = x1; goto joined; }
        sp[n].cluster = gl->cluster; sp[n].x0 = x0; sp[n].x1 = x1; sp[n].rtl = rtl; n++;
    joined:
        pen += gl->advance;
    }
    return n;
}
static float ref_x(const ExShaped *s, size_t offset, size_t text_len) {
    RSpan *sp = malloc((s->nglyphs + 1) * sizeof *sp);
    size_t n = ref_spans(s, sp), i, best = (size_t)-1;
    float x = 0.0f; uint32_t bc = 0; int have = 0;
    if (n == 0) { free(sp); return s->base_rtl ? s->width : 0.0f; }
    for (i = 0; i < n; i++) if (sp[i].cluster == offset) { float c = sp[i].rtl ? sp[i].x1 : sp[i].x0; if (!have || (sp[i].rtl ? c > x : c < x)) x = c; have = 1; }
    if (!have) {
        for (i = 0; i < n; i++) if (sp[i].cluster < offset || offset >= text_len) if (best == (size_t)-1 || sp[i].cluster >= bc) { best = i; bc = sp[i].cluster; }
        if (best != (size_t)-1) x = sp[best].rtl ? sp[best].x0 : sp[best].x1;
    }
    free(sp);
    return x;
}
static size_t ref_off(const ExShaped *s, float x, size_t text_len) {
    RSpan *sp = malloc((s->nglyphs + 1) * sizeof *sp);
    size_t n = ref_spans(s, sp), i, k, pick = 0, start, end = text_len, r;
    float best = 1e30f, mid;
    if (n == 0) { free(sp); return 0; }
    for (i = 0; i < n; i++) { float d = x < sp[i].x0 ? sp[i].x0 - x : (x > sp[i].x1 ? x - sp[i].x1 : 0.0f); if (d < best) { best = d; pick = i; } }
    start = sp[pick].cluster;
    for (k = 0; k < n; k++) if (sp[k].cluster > start && sp[k].cluster < end) end = sp[k].cluster;
    mid = (sp[pick].x0 + sp[pick].x1) / 2.0f;
    r = (sp[pick].rtl ? !(x >= mid) : x >= mid) ? end : start;
    free(sp);
    return r;
}

static void test_caret_geometry(ExFontLib *lib, ExFont *f) {
    static const char *texts[] = {
        "plain left to right text with some words", "", "x", "a\tb\t\tc", "e\xCC\x81" "e\xCC\x81 marks", "fi fl ffi ligatures AV",
        "\xD7\xA9\xD7\x9C\xD7\x95\xD7\x9D", "abc \xD7\xA9\xD7\x9C\xD7\x95\xD7\x9D def", "\xD9\x85\xD8\xB1\xD8\xAD\xD8\xA8\xD8\xA7 and 12 34",
        "\xF0\x9F\x91\x8D\xE2\x80\x8D\xF0\x9F\x98\x80 emoji \xF0\x9F\x87\xBA\xF0\x9F\x87\xB8", "\xE6\xBC\xA2\xE5\xAD\x97 CJK", "a\xFF\xC3z bad", "   spaces   ",
    };
    size_t t, off, bad = 0, checks = 0;
    for (t = 0; t < sizeof texts / sizeof texts[0]; t++) {
        ExShaped sh;
        size_t len = strlen(texts[t]);
        float xs;
        if (ex_shape(lib, f, 20, texts[t], len, &sh) != 0) { CHECK(0); continue; }
        for (off = 0; off <= len + 1; off++) { checks++; if (ex_shaped_x_for_offset(&sh, off, len) != ref_x(&sh, off, len)) { bad++; fprintf(stderr, "x mismatch: text %zu offset %zu\n", t, off); } }
        for (xs = -30.0f; xs <= sh.width + 30.0f; xs += 0.73f) { checks++; if (ex_shaped_offset_for_x(&sh, xs, len) != ref_off(&sh, xs, len)) { bad++; fprintf(stderr, "offset mismatch: text %zu x %.2f\n", t, xs); } }
        ex_shaped_free(&sh);
    }
    fprintf(stderr, "caret geometry: %zu checks against the plain scan, %zu differ\n", checks, bad);
    CHECK(bad == 0 && checks > 1000);
    {   /* a long paragraph: the spans are made once, so many queries cost little (a count, not a time: the wrap of a 300 KB line asked 3,000 times) */
        size_t len = 200000, k;
        char *big = malloc(len + 1);
        ExShaped sh;
        for (k = 0; k < len; k++) big[k] = (k % 7 == 6) ? ' ' : (char)('a' + k % 26);
        big[len] = 0;
        if (big && ex_shape(lib, f, 16, big, len, &sh) == 0) {
            for (k = 0; k < 3000; k++) {
                size_t o = (k * 6151) % len;
                float x = ex_shaped_x_for_offset(&sh, o, len);
                size_t back = ex_shaped_offset_for_x(&sh, x + 0.01f, len);
                if (back != o && k < 50) { CHECK(back == o); }
            }
            CHECK(k == 3000 && ex_shaped_x_for_offset(&sh, 0, len) == 0.0f && ex_shaped_offset_for_x(&sh, sh.width + 5.0f, len) == len);
            ex_shaped_free(&sh);
        }
        free(big);
    }
}

int main(int argc, char **argv) {
    const char *unicode_dir = argc > 1 ? argv[1] : "third_party/unicode";
    const char *fonts_dir = argc > 2 ? argv[2] : "tests/fonts";
    ExFontLib *lib = ex_fontlib_create();
    ExFont *ui;
    ExFontDb *db;
    ExFontScanStats st;
    const char *dirs[1];
    ExShaped sh;
    size_t i;

    test_grapheme_file(unicode_dir);

    /* hand-written boundary checks */
    CHECK(ex_grapheme_next("e\xCC\x81x", 4, 0) == 3);                         /* e + combining acute */
    CHECK(ex_grapheme_next("\r\n", 2, 0) == 2);                               /* CR LF */
    CHECK(ex_grapheme_next("\xF0\x9F\x87\xBA\xF0\x9F\x87\xB8x", 9, 0) == 8);  /* flag: two regional indicators */
    CHECK(ex_grapheme_next("\xF0\x9F\x91\x8D\xE2\x80\x8D\xF0\x9F\x98\x80", 11, 0) == 11); /* emoji ZWJ sequence */
    CHECK(ex_grapheme_next("\xE0\xA4\x95\xE0\xA5\x8D\xE0\xA4\xB7", 9, 0) == 9); /* Devanagari conjunct (GB9c) */
    CHECK(ex_grapheme_next("ab", 2, 0) == 1 && ex_grapheme_next("ab", 2, 1) == 2 && ex_grapheme_next("ab", 2, 2) == 2);

    CHECK(lib != NULL);
    ui = ex_font_builtin(lib, EX_FONT_UI_REGULAR);
    CHECK(ui != NULL);

    /* the font scan finds fonts, and fallback uses them */
    dirs[0] = fonts_dir;
    db = ex_fontdb_scan(dirs, 1, "", &st);
    CHECK(db != NULL && st.faces >= 4 && st.files_opened >= 4);
    {
        ExFontDb *system = ex_fontdb_scan(NULL, 0, "", &st);
        fprintf(stderr, "system fonts found: %d faces in %d folders\n", st.faces, st.folders_visited);
        ex_fontdb_free(system);
    }
    ex_fontlib_set_db(lib, db, 1);

    /* Latin: one run, one glyph per letter, clusters are byte offsets */
    sh = shape(lib, ui, 20, "Hello");
    CHECK(sh.nglyphs == 5 && sh.nruns == 1 && sh.runs[0].level == 0 && sh.runs[0].script == EX_TAG('L', 'a', 't', 'n'));
    for (i = 0; i < sh.nglyphs; i++) CHECK(sh.glyphs[i].cluster == i && sh.glyphs[i].glyph != 0 && sh.glyphs[i].advance > 0);
    CHECK(sh.width > 40 && sh.width < 100 && !sh.base_rtl);
    ex_shaped_free(&sh);

    /* a tab is as wide as four spaces (ISSUES 129): it was a zero-width control, so text and lists indented with tabs did not move */
    {
        ExShaped tab = shape(lib, ui, 20, "\tx"), sp = shape(lib, ui, 20, "    x"), x = shape(lib, ui, 20, "x"), two = shape(lib, ui, 20, "\t\tx");
        fprintf(stderr, "tab+x %.2f, 4 spaces+x %.2f, x %.2f, 2 tabs+x %.2f\n", tab.width, sp.width, x.width, two.width);
        CHECK(tab.nglyphs == 2 && tab.glyphs[0].cluster == 0 && tab.glyphs[1].cluster == 1);
        CHECK(tab.width - x.width > 10.0f);                                          /* the tab has a width */
        CHECK(fabsf(tab.width - sp.width) < 0.01f);                                  /* the same as four spaces */
        CHECK(fabsf((two.width - x.width) - 2.0f * (tab.width - x.width)) < 0.01f);  /* and each tab adds the same */
        ex_shaped_free(&tab); ex_shaped_free(&sp); ex_shaped_free(&x); ex_shaped_free(&two);
    }

    /* kerning from the font's GPOS table: AV is tighter than A + V */
    {
        ExShaped av = shape(lib, ui, 100, "AV"), a = shape(lib, ui, 100, "A"), v = shape(lib, ui, 100, "V");
        fprintf(stderr, "AV %.2f, A %.2f + V %.2f\n", av.width, a.width, v.width);
        CHECK(av.width < a.width + v.width);
        ex_shaped_free(&av); ex_shaped_free(&a); ex_shaped_free(&v);
    }

    /* combining mark: one cluster, both code points map to cluster 0 */
    sh = shape(lib, ui, 20, "e\xCC\x81z");
    CHECK(sh.nglyphs >= 2);
    CHECK(sh.glyphs[0].cluster == 0);
    CHECK(sh.glyphs[sh.nglyphs - 1].cluster == 3);
    for (i = 0; i + 1 < sh.nglyphs; i++) CHECK(sh.glyphs[i].cluster == 0);
    ex_shaped_free(&sh);

    /* Arabic: right to left run in a fallback font, joined forms */
    {
        const char *ar = "\xD9\x85\xD8\xB1\xD8\xAD\xD8\xA8\xD8\xA7"; /* مرحبا */
        sh = shape(lib, ui, 24, ar);
        CHECK(sh.nruns == 1 && sh.runs[0].level == 1 && sh.base_rtl);
        CHECK(run_has_family(&sh, 0, "Noto Sans Arabic"));
        CHECK(sh.runs[0].script == EX_TAG('A', 'r', 'a', 'b'));
        /* the font splits some letters into base and dot (ccmp), so there are at least five glyphs */
        CHECK(sh.nglyphs >= 5 && sh.nglyphs <= 7);
        /* visual order is right to left: the first glyph on screen belongs to the last letter */
        CHECK(sh.glyphs[0].cluster == 8 && sh.glyphs[sh.nglyphs - 1].cluster == 0);
        for (i = 0; i + 1 < sh.nglyphs; i++) CHECK(sh.glyphs[i].cluster >= sh.glyphs[i + 1].cluster);
        /* shaping chose joining forms: the first letter (initial form) is not its nominal glyph */
        {
            ExFont *af = sh.runs[0].font;
            CHECK(sh.glyphs[sh.nglyphs - 1].glyph != ex_font_glyph_index(af, 0x0645));
        }
        ex_shaped_free(&sh);
    }

    /* Hebrew: right to left, no joining, glyph per letter */
    sh = shape(lib, ui, 24, "\xD7\xA9\xD7\x9C\xD7\x95\xD7\x9D"); /* שלום */
    CHECK(sh.nruns == 1 && sh.runs[0].level == 1 && sh.nglyphs == 4 && run_has_family(&sh, 0, "Noto Sans Hebrew"));
    CHECK(sh.glyphs[0].cluster == 6 && sh.glyphs[3].cluster == 0);
    ex_shaped_free(&sh);

    /* mixed bidi, left to right paragraph: abc | Hebrew | def */
    {
        const char *t = "abc \xD7\xA9\xD7\x9C\xD7\x95\xD7\x9D def";
        sh = shape(lib, ui, 20, t);
        CHECK(!sh.base_rtl && sh.nruns >= 3);
        CHECK(sh.runs[0].text_start == 0 && sh.runs[0].level == 0);
        CHECK(sh.runs[sh.nruns - 1].text_end == strlen(t) && sh.runs[sh.nruns - 1].level == 0);
        {
            int saw_rtl = 0;
            for (i = 0; i < sh.nruns; i++) if (sh.runs[i].level == 1) { saw_rtl = 1; CHECK(run_has_family(&sh, i, "Noto Sans Hebrew")); }
            CHECK(saw_rtl);
        }
        ex_shaped_free(&sh);
    }

    /* right to left paragraph (first strong character is Hebrew): the Latin word
     * is on the left on screen but later in the text */
    {
        const char *t = "\xD7\xA9\xD7\x9C\xD7\x95\xD7\x9D abc";
        sh = shape(lib, ui, 20, t);
        CHECK(sh.base_rtl && sh.nruns >= 2);
        CHECK(sh.runs[0].text_end == strlen(t));                 /* first on screen: the end of the text */
        CHECK(sh.runs[0].level == 2);                            /* Latin inside RTL: level 2 */
        CHECK(sh.runs[sh.nruns - 1].text_start == 0);            /* last on screen: the Hebrew at the start */
        ex_shaped_free(&sh);
    }

    /* CJK: fallback font, one glyph per ideograph, Han script */
    sh = shape(lib, ui, 24, "\xE4\xBD\xA0\xE5\xA5\xBD"); /* 你好 */
    CHECK(sh.nruns == 1 && sh.nglyphs == 2 && run_has_family(&sh, 0, "Noto Sans SC"));
    CHECK(sh.runs[0].script == EX_TAG('H', 'a', 'n', 'i') && sh.glyphs[0].glyph != 0 && sh.glyphs[1].cluster == 3);
    ex_shaped_free(&sh);

    /* emoji: color font, own run, between two Latin runs */
    sh = shape(lib, ui, 24, "a\xF0\x9F\x98\x80" "b");
    CHECK(sh.nruns == 3 && sh.nglyphs == 3);
    CHECK(!sh.runs[0].color && sh.runs[1].color && !sh.runs[2].color);
    CHECK(run_has_family(&sh, 1, "Noto Color Emoji") && sh.glyphs[1].cluster == 1 && sh.glyphs[2].cluster == 5);
    CHECK(sh.glyphs[1].glyph != 0);
    {
        ExGlyphBitmap bm;
        CHECK(ex_font_rasterize(sh.runs[1].font, sh.glyphs[1].glyph, 24, &bm) == 0);
        CHECK(bm.color && bm.rgba && bm.width > 8 && bm.height > 8 && bm.width <= 40);
        {
            long opaque = 0;
            int k;
            for (k = 0; k < bm.width * bm.height; k++) if (bm.rgba[k * 4 + 3] > 200) opaque++;
            CHECK(opaque > 50);
        }
    }
    ex_shaped_free(&sh);

    /* emoji ZWJ sequence stays one cluster in one run */
    sh = shape(lib, ui, 24, "\xF0\x9F\x91\x8D\xE2\x80\x8D\xF0\x9F\x98\x80");
    CHECK(sh.nruns == 1 && sh.runs[0].color && sh.runs[0].text_end == 11);
    ex_shaped_free(&sh);

    /* a code point no font has: the primary font's missing-glyph box, no crash */
    sh = shape(lib, ui, 20, "\xE0\xB8\x81"); /* Thai KO KAI */
    CHECK(sh.nruns == 1 && sh.nglyphs >= 1 && sh.glyphs[0].glyph == 0 && sh.glyphs[0].font == ui);
    ex_shaped_free(&sh);

    /* control characters and empty input */
    sh = shape(lib, ui, 20, "a\tb\n");
    CHECK(sh.nglyphs >= 2);
    ex_shaped_free(&sh);
    CHECK(ex_shape(lib, ui, 20, "", 0, &sh) == 0 && sh.nglyphs == 0 && sh.nruns == 0);
    {   /* malformed UTF-8 */
        const char bad[] = "a\xFF\xC3z";
        CHECK(ex_shape(lib, ui, 20, bad, sizeof bad - 1, &sh) == 0 && sh.nglyphs >= 3);
        ex_shaped_free(&sh);
    }

    test_caret_geometry(lib, ui);
    ex_fontlib_destroy(lib);
    return failures ? 1 : 0;
}
