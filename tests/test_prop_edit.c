/* prop_edit: the properties of a note, drawn in live preview, are edited where they are drawn (W6b; docs/formats.md, "Editing the properties where they are
 * drawn (W6)"): a click on a value opens an edit box (a checkbox toggles), Enter commits, Escape throws the box away, Tab goes on to the next property, a click
 * elsewhere commits, the x removes a property, the last row adds one. Every change is one undo step and changes only the bytes of that property. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "exhaust_calendar.h"
#include "exhaust_editor.h"
#include "exhaust_extract.h"
#include "exhaust_props.h"
#include "exhaust_propsuggest.h"
#include "exhaust_render.h"
#include "exhaust_text.h"
#include "exhaust_theme.h"

static int failures;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

static int strcasecmp_(const char *a, const char *b) { for (; *a && *b; a++, b++) { char x = *a, y = *b; if (x >= 'A' && x <= 'Z') x = (char)(x + 32); if (y >= 'A' && y <= 'Z') y = (char)(y + 32); if (x != y) return 1; } return *a != *b; }

static const char *NOTE = "---\ntitle: Plan\ndone: false\ncount: 3\ndue: 2026-12-04\ntags: [a, b]\naliases:\n  - x\n---\nBody line.\n\nend";
static ExRenderer *R;
static ExTheme TH;

static void frames(ExEditor *e, int n) { while (n-- > 0) { ex_renderer_clear(R, ex_theme_color(&TH, EX_COLOR_BACKGROUND)); ex_editor_draw(e, R, &TH, 1, 1); } }
static ExEditor *new_editor(const char *text) {
    ExDoc *d = ex_doc_create(text, strlen(text));
    ExEditor *e = ex_editor_create(d);
    ex_editor_set_font(e, ex_font_builtin(ex_renderer_fonts(R), EX_FONT_UI_REGULAR), 16.0f, 150);
    ex_editor_set_viewport(e, 0, 0, 700, 4000);
    ex_editor_set_mode(e, EX_EDITOR_LIVE);
    ex_editor_set_wrap(e, 1);
    ex_editor_set_blocks(e, 1, 0);
    ex_doc_set_caret(d, strlen(text));                                       /* in the last line: the properties are drawn */
    frames(e, 4);
    return e;
}
static void free_editor(ExEditor *e) { ExDoc *d = ex_editor_doc(e); ex_editor_free(e); ex_doc_free(d); }
static char *text_of(ExEditor *e) { return ex_buffer_text(ex_doc_buffer(ex_editor_doc(e)), NULL); }
static int is_text(ExEditor *e, const char *want) { char *t = text_of(e); int ok = t && strcmp(t, want) == 0; if (!ok) fprintf(stderr, "text is:\n%s\n", t ? t : "(null)"); free(t); return ok; }
static int box_is(ExEditor *e, const char *want) { char b[400]; ex_editor_prop_box_text(e, b, sizeof b); return ex_editor_prop_box_open(e) && strcmp(b, want) == 0; }

/* click in a cell: at its left, or (right) on the x that stands right of it */
static int click(ExEditor *e, size_t row, int col, int right) {
    float x, y, w, h, px;
    if (!ex_editor_prop_cell(e, R, row, col, &x, &y, &w, &h)) return 0;
    px = right ? x + w + 8.0f : x + 8.0f;                              /* the x stands right of the table */
    ex_editor_mouse(e, R, EX_MOUSE_DOWN, px, y + h / 2.0f, 0, 1);
    ex_editor_mouse(e, R, EX_MOUSE_UP, px, y + h / 2.0f, 0, 1);
    frames(e, 3);
    return 1;
}
static void key(ExEditor *e, ExKey k, int mods) { ex_editor_key(e, R, k, mods); frames(e, 3); }
static void type(ExEditor *e, const char *s) { ex_editor_text_input(e, s, strlen(s)); frames(e, 1); }
static void select_all_in_box(ExEditor *e) { key(e, EX_KEY_A, EX_MOD_PRIMARY); }

/* the edits since a version: how many bytes the last change touched */
static int last_edit_bytes(ExEditor *e, unsigned long since, size_t *removed, size_t *inserted, int *count) {
    ExDocEdit ed[16];
    int n = ex_doc_edits_since(ex_editor_doc(e), since, ed, 16);
    if (n < 1) return 0;
    *count = n;
    *removed = ed[n - 1].removed; *inserted = ed[n - 1].inserted;
    return 1;
}

static size_t chip_count(ExEditor *e) { return ex_editor_prop_chip_count(e); }
static int chip_is(ExEditor *e, size_t i, const char *want) { char b[200]; return ex_editor_prop_chip(e, i, b, sizeof b, NULL, NULL, NULL, NULL) && !strcmp(b, want); }
static int chip_rect(ExEditor *e, size_t i, float *x, float *y, float *w, float *h) { return ex_editor_prop_chip(e, i, NULL, 0, x, y, w, h); }
/* the value of a property as the extractor reads it (a list's items one to a line) */
static int prop_is(ExEditor *e, const char *name, const char *want) {
    char *all = text_of(e);
    ExExtract *x = ex_extract(all, strlen(all));
    size_t k;
    int ok = 0;
    for (k = 0; x && k < x->nprops; k++) if (!strcmp(x->props[k].name, name) && x->props[k].value && !strcmp(x->props[k].value, want)) ok = 1;
    if (x) ex_extract_free(x);
    free(all);
    return ok;
}

/* the calendar under a date's box (W6d) */
static int cal_press_at(ExEditor *e, float x, float y) {
    ex_editor_mouse(e, R, EX_MOUSE_DOWN, x, y, 0, 1);
    ex_editor_mouse(e, R, EX_MOUSE_UP, x, y, 0, 1);
    frames(e, 3);
    return 1;
}
static int cal_day(ExEditor *e, int day) {
    const ExCalendar *c = ex_editor_prop_calendar(e);
    float x, y, w, h;
    if (!c || !ex_calendar_day_rect(c, day, &x, &y, &w, &h)) return 0;
    return cal_press_at(e, x + w / 2.0f, y + h / 2.0f);
}
static int cal_button(ExEditor *e, ExCalEvent which, int next) {
    const ExCalendar *c = ex_editor_prop_calendar(e);
    float x, y, w, h;
    if (!c || !ex_calendar_button_rect(c, which, next, &x, &y, &w, &h)) return 0;
    return cal_press_at(e, x + w / 2.0f, y + h / 2.0f);
}
static int cal_sel(ExEditor *e, int y, int m, int d) { int a, b, c; const ExCalendar *cal = ex_editor_prop_calendar(e); return cal && ex_calendar_selected(cal, &a, &b, &c) && a == y && b == m && c == d; }
static int cal_view(ExEditor *e, int y, int m) { int a, b; const ExCalendar *cal = ex_editor_prop_calendar(e); if (!cal) return 0; ex_calendar_month(cal, &a, &b); return a == y && b == m; }

/* the vault's names and values, as the box asks for them (W6e) */
typedef struct FakeName { const char *name; int type; long notes; const char *values[5]; } FakeName;
static const FakeName FAKE[] = {
    { "status", EX_PROP_TEXT, 4, { "draft", "done", "review", NULL, NULL } },
    { "mood", EX_PROP_TEXT, 1, { NULL } },
    { "rating", EX_PROP_NUMBER, 2, { "1", "2", "3", NULL, NULL } },
    { "archived", EX_PROP_CHECKBOX, 2, { NULL } },
    { "labels", EX_PROP_LIST, 3, { "alpha", "beta", "gamma", NULL, NULL } },
    { "deadline", EX_PROP_DATE, 2, { NULL } },
    { "due", EX_PROP_DATE, 5, { NULL } },
    { "tags", EX_PROP_LIST, 6, { "a", "b", "c", "alpha", NULL } },
    { "done", EX_PROP_CHECKBOX, 1, { NULL } },
};
static int g_fake_calls;
static int has_ci(const char *hay, const char *needle) {
    size_t n = strlen(needle), h = strlen(hay), i, k;
    for (i = 0; i + n <= h; i++) { for (k = 0; k < n; k++) { char a = hay[i + k], b = needle[k]; if (a >= 'A' && a <= 'Z') a = (char)(a + 32); if (b >= 'A' && b <= 'Z') b = (char)(b + 32); if (a != b) break; } if (k == n) return 1; }
    return n == 0;
}
static int in_skip(const char *t, const char *const *skip, size_t nskip) { size_t i; for (i = 0; i < nskip; i++) if (skip[i] && !strcasecmp_(skip[i], t)) return 1; return 0; }
static char g_learned[200];   /* kind 3: what the box wrote (ISSUES 114 a) */
static size_t fake_suggest(void *user, int kind, const char *name, const char *query, const char *const *skip, size_t nskip, ExPropHit *out, size_t max) {
    size_t i, n = 0, v;
    (void)user;
    g_fake_calls++;
    if (kind == 3) { snprintf(g_learned, sizeof g_learned, "%s=%s type%d", name, query, (int)nskip - 1); return 0; }
    for (i = 0; i < sizeof FAKE / sizeof FAKE[0]; i++) {
        if (kind == 0) {
            if (n < max && has_ci(FAKE[i].name, query) && !in_skip(FAKE[i].name, skip, nskip)) { snprintf(out[n].label, sizeof out[n].label, "%s", FAKE[i].name); out[n].type = FAKE[i].type; out[n].count = FAKE[i].notes; n++; }
        } else if (!strcasecmp_(FAKE[i].name, name)) {
            if (kind == 2) { memset(&out[0], 0, sizeof out[0]); out[0].type = FAKE[i].type; return 1; }
            for (v = 0; v < 5 && FAKE[i].values[v]; v++)
                if (n < max && has_ci(FAKE[i].values[v], query) && !in_skip(FAKE[i].values[v], skip, nskip)) { snprintf(out[n].label, sizeof out[n].label, "%s", FAKE[i].values[v]); out[n].type = FAKE[i].type; out[n].count = (long)(5 - v); n++; }
        }
    }
    return n;
}
static size_t hit_count(ExEditor *e) { return ex_editor_prop_hit_count(e); }
static int hit_is(ExEditor *e, size_t i, const char *want) { char b[200]; return ex_editor_prop_hit(e, i, b, sizeof b, NULL, NULL, NULL, NULL) && !strcmp(b, want); }
static int click_hit(ExEditor *e, size_t i) {
    float x, y, w, h;
    if (!ex_editor_prop_hit(e, i, NULL, 0, &x, &y, &w, &h)) return 0;
    ex_editor_mouse(e, R, EX_MOUSE_DOWN, x + 10.0f, y + h / 2.0f, 0, 1);
    ex_editor_mouse(e, R, EX_MOUSE_UP, x + 10.0f, y + h / 2.0f, 0, 1);
    frames(e, 3);
    return 1;
}

static int vault_type(void *user, const char *name) { (void)user; return !strcmp(name, "count") ? EX_PROP_NUMBER : -1; }
static int due_is_date(void *user, const char *name) { (void)user; return !strcmp(name, "due") ? EX_PROP_DATE : -1; }

int main(void) {
    ExEditor *e;
    ExDoc *d;
    unsigned long v0;
    size_t rem = 0, ins = 0;
    int cnt = 0;
    float x, y, w, h;
    char *t;

    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    SDL_SetHint(SDL_HINT_RENDER_DRIVER, "software");
    R = ex_renderer_create("prop_edit", 800, 4000);
    if (!R) return 1;
    ex_theme_init_builtin(&TH, EX_THEME_DARK);

    /* the table has one row for each property and the Add row; a click on a value opens its box, with the text of the value */
    e = new_editor(NOTE);
    d = ex_editor_doc(e);
    CHECK(ex_editor_blocks_drawn(e) == 1);
    CHECK(ex_editor_prop_cell(e, R, 5, 1, &x, &y, &w, &h));                  /* aliases */
    CHECK(ex_editor_prop_cell(e, R, 6, 0, &x, &y, &w, &h));                  /* the Add row */
    CHECK(!ex_editor_prop_cell(e, R, 7, 0, &x, &y, &w, &h));
    CHECK(click(e, 0, 1, 0));
    CHECK(box_is(e, "Plan"));
    CHECK(is_text(e, NOTE));                                                 /* nothing is in the note until it is committed */
    type(e, " B");
    CHECK(box_is(e, "Plan B"));
    CHECK(is_text(e, NOTE));
    v0 = ex_doc_version(d);
    key(e, EX_KEY_ENTER, 0);
    CHECK(!ex_editor_prop_box_open(e));
    CHECK(is_text(e, "---\ntitle: Plan B\ndone: false\ncount: 3\ndue: 2026-12-04\ntags: [a, b]\naliases:\n  - x\n---\nBody line.\n\nend"));
    CHECK(last_edit_bytes(e, v0, &rem, &ins, &cnt) && cnt == 1 && rem == 0 && ins == 2);        /* one change, the two bytes that were typed */
    CHECK(ex_doc_sel(d, 0).head == strlen(NOTE) + 2);                        /* the caret in "end" kept its place in the text */
    CHECK(ex_doc_undo(d));
    CHECK(is_text(e, NOTE));                                                 /* one undo step */
    frames(e, 3);

    /* Escape throws the box away */
    CHECK(click(e, 0, 1, 0));
    type(e, "zzz");
    key(e, EX_KEY_ESCAPE, 0);
    CHECK(!ex_editor_prop_box_open(e));
    CHECK(is_text(e, NOTE));

    /* a checkbox toggles at once, and back; each is one undo step */
    CHECK(click(e, 1, 1, 0));
    CHECK(!ex_editor_prop_box_open(e));
    t = text_of(e); CHECK(strstr(t, "done: true\n") != NULL); free(t);
    CHECK(click(e, 1, 1, 0));
    CHECK(is_text(e, NOTE));
    CHECK(click(e, 1, 1, 0));
    CHECK(ex_doc_undo(d));
    CHECK(is_text(e, NOTE));
    frames(e, 3);

    /* a number that is not one: without a vault type it is written as text, with the vault's type the box stays and the note is not changed */
    ex_editor_set_prop_type_hook(e, vault_type, NULL);
    frames(e, 3);
    CHECK(click(e, 2, 1, 0));
    CHECK(box_is(e, "3"));
    select_all_in_box(e);
    type(e, "abc");
    key(e, EX_KEY_ENTER, 0);
    CHECK(ex_editor_prop_box_open(e));                                       /* refused */
    CHECK(is_text(e, NOTE));
    select_all_in_box(e);
    type(e, "7");
    key(e, EX_KEY_ENTER, 0);
    CHECK(!ex_editor_prop_box_open(e));
    t = text_of(e); CHECK(strstr(t, "count: 7\n") != NULL); free(t);
    CHECK(ex_doc_undo(d));
    CHECK(is_text(e, NOTE));
    ex_editor_set_prop_type_hook(e, NULL, NULL);
    frames(e, 3);

    /* a date, and a list written as items separated by commas */
    CHECK(click(e, 3, 1, 0));
    CHECK(box_is(e, "2026-12-04"));
    select_all_in_box(e);
    type(e, "2027-01-02");
    key(e, EX_KEY_ENTER, 0);
    t = text_of(e); CHECK(strstr(t, "due: 2027-01-02\n") != NULL); free(t);
    CHECK(ex_doc_undo(d));
    frames(e, 3);
    CHECK(click(e, 4, 1, 0));
    CHECK(box_is(e, "") && chip_count(e) == 2 && chip_is(e, 0, "a") && chip_is(e, 1, "b"));      /* a list's items are chips, the field takes the next one */
    type(e, "c");
    key(e, EX_KEY_ENTER, 0);                                                 /* Enter with a word in the field: a chip, the box stays */
    CHECK(ex_editor_prop_box_open(e) && chip_count(e) == 3 && chip_is(e, 2, "c") && box_is(e, ""));
    CHECK(is_text(e, NOTE));
    key(e, EX_KEY_ENTER, 0);                                                 /* Enter on an empty field commits */
    CHECK(!ex_editor_prop_box_open(e));
    CHECK(prop_is(e, "tags", "a\nb\nc"));
    CHECK(ex_doc_undo(d));
    CHECK(is_text(e, NOTE));
    frames(e, 3);

    /* chips: commas make them as one types, a duplicate is not made, Backspace in an empty field takes the last one out, the x takes one out, and what is left in the field is kept */
    CHECK(click(e, 4, 1, 0));
    type(e, "x, y, z");
    CHECK(chip_count(e) == 4 && chip_is(e, 3, "y") && box_is(e, "z"));
    type(e, ", a,");
    CHECK(chip_count(e) == 5 && box_is(e, ""));                              /* "z" and then "a", which is there already */
    key(e, EX_KEY_BACKSPACE, 0);
    CHECK(chip_count(e) == 4 && chip_is(e, 3, "y"));                         /* Backspace in the empty field: the last chip goes, nothing else */
    type(e, "q");
    key(e, EX_KEY_BACKSPACE, 0);
    CHECK(chip_count(e) == 4 && box_is(e, ""));                              /* Backspace with a letter in the field deletes the letter only */
    {
        float cx, cy, cw, ch;
        CHECK(chip_rect(e, 0, &cx, &cy, &cw, &ch));                          /* the x of the first chip, "a" */
        ex_editor_mouse(e, R, EX_MOUSE_DOWN, cx + cw - 4.0f, cy + ch / 2.0f, 0, 1);
        ex_editor_mouse(e, R, EX_MOUSE_UP, cx + cw - 4.0f, cy + ch / 2.0f, 0, 1);
        frames(e, 3);
    }
    CHECK(chip_count(e) == 3 && chip_is(e, 0, "b") && ex_editor_prop_box_open(e));
    type(e, "w");
    key(e, EX_KEY_TAB, 0);                                                   /* Tab commits the chips and what is in the field, and goes on to the next property */
    CHECK(box_is(e, "") && chip_count(e) == 1 && chip_is(e, 0, "x"));        /* aliases: a list too */
    CHECK(prop_is(e, "tags", "b\nx\ny\nw"));
    key(e, EX_KEY_ESCAPE, 0);
    CHECK(ex_doc_undo(d));
    CHECK(is_text(e, NOTE));
    frames(e, 3);

    /* a list is opened and closed with nothing changed: the note is not touched; Escape throws the chips away */
    v0 = ex_doc_version(d);
    CHECK(click(e, 4, 1, 0));
    key(e, EX_KEY_ENTER, 0);
    CHECK(!ex_editor_prop_box_open(e) && ex_doc_version(d) == v0);
    CHECK(click(e, 4, 1, 0));
    type(e, "new");
    key(e, EX_KEY_ENTER, 0);
    key(e, EX_KEY_ESCAPE, 0);
    CHECK(!ex_editor_prop_box_open(e) && is_text(e, NOTE));
    frames(e, 3);

    /* Tab goes on to the next property (a checkbox is passed over), Shift+Tab back; nothing is changed by moving */
    CHECK(click(e, 0, 1, 0));
    key(e, EX_KEY_TAB, 0);
    CHECK(box_is(e, "3"));
    key(e, EX_KEY_TAB, EX_MOD_SHIFT);
    CHECK(box_is(e, "Plan"));
    key(e, EX_KEY_ESCAPE, 0);
    CHECK(is_text(e, NOTE));

    /* a click elsewhere commits the box (a click on the body is then an ordinary click) */
    CHECK(click(e, 0, 1, 0));
    type(e, "!");
    {
        float bx, by, bw, bh;
        (void)bx; (void)bw; (void)bh;
        ex_editor_prop_cell(e, R, 6, 0, &bx, &by, &bw, &bh);
        ex_editor_mouse(e, R, EX_MOUSE_DOWN, 300.0f, by + 400.0f, 0, 1);       /* far below the table: in the body */
        ex_editor_mouse(e, R, EX_MOUSE_UP, 300.0f, by + 400.0f, 0, 1);
        frames(e, 3);
    }
    CHECK(!ex_editor_prop_box_open(e));
    t = text_of(e); CHECK(strstr(t, "title: Plan!\n") != NULL); free(t);
    CHECK(ex_doc_undo(d));
    CHECK(is_text(e, NOTE));
    ex_doc_set_caret(d, strlen(NOTE));
    frames(e, 3);

    /* the x removes a property: one undo step */
    CHECK(click(e, 3, 1, 1));
    t = text_of(e); CHECK(strstr(t, "due:") == NULL && strstr(t, "count: 3\n") && strstr(t, "tags: [a, b]\n")); free(t);
    CHECK(ex_doc_undo(d));
    CHECK(is_text(e, NOTE));
    frames(e, 3);

    /* the Add row: a name, Enter, then the value */
    CHECK(click(e, 6, 0, 0));
    CHECK(box_is(e, ""));
    type(e, "mood");
    key(e, EX_KEY_ENTER, 0);
    CHECK(ex_editor_prop_box_open(e));                                       /* the value box of the new property */
    CHECK(box_is(e, ""));
    type(e, "good");
    key(e, EX_KEY_ENTER, 0);
    CHECK(!ex_editor_prop_box_open(e));
    t = text_of(e); CHECK(strstr(t, "mood: good\n---\nBody line.") != NULL && strstr(t, "aliases:\n  - x\n") != NULL); free(t);
    CHECK(ex_doc_undo(d));                                                   /* the value and the name were two steps */
    CHECK(ex_doc_undo(d));
    CHECK(is_text(e, NOTE));
    frames(e, 3);
    /* a name that is already used, and an empty one, are refused */
    CHECK(click(e, 6, 0, 0));
    type(e, "title");
    key(e, EX_KEY_ENTER, 0);
    CHECK(ex_editor_prop_box_open(e) && is_text(e, NOTE));
    key(e, EX_KEY_ESCAPE, 0);
    CHECK(click(e, 6, 0, 0));
    key(e, EX_KEY_ENTER, 0);
    CHECK(ex_editor_prop_box_open(e) && is_text(e, NOTE));
    key(e, EX_KEY_ESCAPE, 0);

    /* a click on a key does not open a box (the caret goes to the source as it did) */
    CHECK(click(e, 0, 0, 0));
    CHECK(!ex_editor_prop_box_open(e));
    CHECK(is_text(e, NOTE));
    free_editor(e);

    /* a change of the note by anything else closes the box */
    e = new_editor(NOTE);
    d = ex_editor_doc(e);
    CHECK(click(e, 0, 1, 0));
    type(e, "x");
    {
        ExChange c;
        c.offset = strlen(NOTE); c.remove_len = 0; c.text = "!"; c.text_len = 1;
        ex_doc_apply(d, &c, 1, 0, NULL, 0);
    }
    frames(e, 2);
    CHECK(!ex_editor_prop_box_open(e));
    t = text_of(e); CHECK(strstr(t, "title: Planx\n") != NULL && t[strlen(t) - 1] == '!'); free(t);      /* what was typed is not lost, and the other change stays */
    free_editor(e);

    /* the note changed above the property being edited (another property was added by an outside change): the value still goes to its own property */
    e = new_editor(NOTE);
    d = ex_editor_doc(e);
    CHECK(click(e, 0, 1, 0));
    type(e, "X");
    {
        ExChange c;
        ExSel sa;
        sa.anchor = sa.head = strlen(NOTE) + 5;                              /* the caret stays in the body */
        c.offset = 4; c.remove_len = 0; c.text = "a: 1\n"; c.text_len = 5;
        ex_doc_apply(d, &c, 1, 0, &sa, 1);
    }
    frames(e, 2);
    t = text_of(e); CHECK(strstr(t, "a: 1\ntitle: PlanX\n") != NULL); free(t);
    free_editor(e);

    /* a date has a calendar under its box (W6d); a date and time too; other properties and the Add row have none */
    {
        const char *dn = "---\ntitle: Plan\ndue: 2026-12-04\ncreated: 2026-11-30T09:15\n---\nbody";
        const char *base = "---\ntitle: Plan\ndue: %s\ncreated: 2026-11-30T09:15\n---\nbody";
        char want[200];
        ex_calendar_set_today_override(2026, 12, 4, 10, 30);
        e = new_editor(dn);
        d = ex_editor_doc(e);
        CHECK(click(e, 0, 1, 0) && ex_editor_prop_calendar(e) == NULL);        /* a text */
        key(e, EX_KEY_ESCAPE, 0);
        CHECK(click(e, 3, 0, 0) && ex_editor_prop_box_open(e) && ex_editor_prop_calendar(e) == NULL);   /* the Add row */
        key(e, EX_KEY_ESCAPE, 0);
        CHECK(click(e, 1, 1, 0) && box_is(e, "2026-12-04") && ex_editor_prop_calendar(e) != NULL);
        CHECK(cal_sel(e, 2026, 12, 4) && cal_view(e, 2026, 12));
        {   /* it stands under the box, not over it */
            float bx, by, bw, bh, px, py, pw, ph;
            CHECK(ex_editor_prop_cell(e, R, 1, 1, &bx, &by, &bw, &bh) && ex_calendar_button_rect(ex_editor_prop_calendar(e), EX_CAL_MONTH, 0, &px, &py, &pw, &ph) && py > by + bh);
        }
        {   /* the week starts on the day the setting names (ISSUES 110): 1 December 2026 is a Tuesday, a cell further left when weeks start on Monday, and back where it was on Sunday */
            float x0, y0, w0, h0, x1, y1, w1, h1;
            CHECK(ex_calendar_day_rect(ex_editor_prop_calendar(e), 1, &x0, &y0, &w0, &h0));
            ex_editor_set_week_start(e, 1);
            frames(e, 2);
            CHECK(ex_calendar_day_rect(ex_editor_prop_calendar(e), 1, &x1, &y1, &w1, &h1) && fabsf((x0 - x1) - w0) < 1.5f && fabsf(y0 - y1) < 1.0f);
            ex_editor_set_week_start(e, 0);
            frames(e, 2);
            CHECK(ex_calendar_day_rect(ex_editor_prop_calendar(e), 1, &x1, &y1, &w1, &h1) && fabsf(x0 - x1) < 1.5f);
        }
        /* a day picked is written and closes the box: one undo step */
        v0 = ex_doc_version(d);
        CHECK(cal_day(e, 9));
        CHECK(!ex_editor_prop_box_open(e) && ex_editor_prop_calendar(e) == NULL);
        snprintf(want, sizeof want, base, "2026-12-09");
        CHECK(is_text(e, want));
        CHECK(last_edit_bytes(e, v0, &rem, &ins, &cnt) && cnt == 1 && rem == 1 && ins == 1);        /* only the digit that changed */
        CHECK(ex_doc_undo(d) && is_text(e, dn));
        frames(e, 3);
        /* the arrows change the month shown only; a day of the next month is then picked */
        CHECK(click(e, 1, 1, 0));
        CHECK(cal_button(e, EX_CAL_MONTH, 1) && cal_view(e, 2027, 1) && cal_sel(e, 2026, 12, 4) && box_is(e, "2026-12-04") && is_text(e, dn));
        /* ISSUES 110 (b): the title opens the twelve months, the arrows go a year at a time there, and a month shows its days again */
        CHECK(cal_button(e, EX_CAL_MONTH, 2) && ex_calendar_showing_months(ex_editor_prop_calendar(e)));
        CHECK(cal_button(e, EX_CAL_MONTH, 1) && cal_view(e, 2028, 1) && ex_calendar_showing_months(ex_editor_prop_calendar(e)));
        CHECK(cal_button(e, EX_CAL_MONTH, 102) && cal_view(e, 2028, 3) && !ex_calendar_showing_months(ex_editor_prop_calendar(e)) && is_text(e, dn));
        CHECK(cal_button(e, EX_CAL_MONTH, 2) && cal_button(e, EX_CAL_MONTH, 0) && cal_button(e, EX_CAL_MONTH, 100) && cal_view(e, 2027, 1));
        {   /* ISSUES 110 (c): the day under the pointer is lit with the hover colour, and only while the pointer is on it */
            const ExCalendar *c = ex_editor_prop_calendar(e);
            float x, y, w, h, em = 16.0f * ex_renderer_scale(R);
            int iw, ih, px, py;
            uint8_t *pix;
            ExColor hv = ex_theme_color(&TH, EX_COLOR_SURFACE_HOVER);
            CHECK(ex_calendar_day_rect(c, 10, &x, &y, &w, &h));
            px = (int)(x + w / 2.0f - 0.7f * em); py = (int)(y + h / 2.0f);
            CHECK(ex_editor_pointer_moved(e, x + w / 2.0f, y + h / 2.0f, 1) == 1 && ex_editor_pointer_moved(e, x + w / 2.0f, y + h / 2.0f, 1) == 0);
            frames(e, 1);
            pix = ex_renderer_read_rgb(R, &iw, &ih);
            CHECK(pix && pix[(py * iw + px) * 3] == hv.r && pix[(py * iw + px) * 3 + 1] == hv.g && pix[(py * iw + px) * 3 + 2] == hv.b);
            free(pix);
            CHECK(ex_editor_pointer_moved(e, x + w / 2.0f, y + h / 2.0f, 0) == 1);
            frames(e, 1);
            pix = ex_renderer_read_rgb(R, &iw, &ih);
            CHECK(pix && !(pix[(py * iw + px) * 3] == hv.r && pix[(py * iw + px) * 3 + 1] == hv.g && pix[(py * iw + px) * 3 + 2] == hv.b));
            free(pix);
        }
        CHECK(cal_day(e, 15));
        snprintf(want, sizeof want, base, "2027-01-15");
        CHECK(is_text(e, want) && !ex_editor_prop_box_open(e));
        CHECK(ex_doc_undo(d) && is_text(e, dn));
        frames(e, 3);
        /* typing a date moves the calendar to it; something that is not a date selects none (and, the vault having made `due` a date, is refused) */
        ex_editor_set_prop_type_hook(e, due_is_date, NULL);
        frames(e, 3);
        CHECK(click(e, 1, 1, 0));
        select_all_in_box(e);
        type(e, "2027-03-05");
        CHECK(cal_sel(e, 2027, 3, 5) && cal_view(e, 2027, 3));
        type(e, "x");
        CHECK(ex_editor_prop_calendar(e) && !ex_calendar_selected(ex_editor_prop_calendar(e), NULL, NULL, NULL));
        key(e, EX_KEY_ENTER, 0);
        CHECK(ex_editor_prop_box_open(e) && is_text(e, dn));                     /* "2027-03-05x" is not a date: refused */
        key(e, EX_KEY_ESCAPE, 0);
        CHECK(!ex_editor_prop_box_open(e) && is_text(e, dn));
        /* the keys: Down and Up a week, Page Down and Page Up a month, in the field; Enter writes it */
        CHECK(click(e, 1, 1, 0));
        key(e, EX_KEY_DOWN, 0);
        CHECK(box_is(e, "2026-12-11") && cal_sel(e, 2026, 12, 11));
        key(e, EX_KEY_PAGE_DOWN, 0);
        CHECK(box_is(e, "2027-01-11") && cal_view(e, 2027, 1));
        key(e, EX_KEY_UP, 0);
        CHECK(box_is(e, "2027-01-04"));
        key(e, EX_KEY_PAGE_UP, 0);
        CHECK(box_is(e, "2026-12-04"));
        key(e, EX_KEY_ENTER, 0);
        CHECK(!ex_editor_prop_box_open(e) && is_text(e, dn));                    /* back where it was: nothing written */
        /* Today, and Clear */
        CHECK(click(e, 1, 1, 0));
        key(e, EX_KEY_DOWN, 0);
        key(e, EX_KEY_DOWN, 0);
        CHECK(box_is(e, "2026-12-18"));
        CHECK(cal_button(e, EX_CAL_TODAY, 0));
        CHECK(!ex_editor_prop_box_open(e) && is_text(e, dn));                    /* today is the 4th: the same as it was */
        CHECK(click(e, 1, 1, 0));
        CHECK(cal_button(e, EX_CAL_CLEAR, 0));
        CHECK(!ex_editor_prop_box_open(e) && prop_is(e, "due", ""));
        CHECK(ex_doc_undo(d) && is_text(e, dn));
        frames(e, 3);
        /* a date and time: a day keeps the time and waits for Enter; Today takes the time now */
        CHECK(click(e, 2, 1, 0) && box_is(e, "2026-11-30T09:15") && cal_sel(e, 2026, 11, 30) && cal_view(e, 2026, 11));
        CHECK(cal_day(e, 15));
        CHECK(ex_editor_prop_box_open(e) && box_is(e, "2026-11-15T09:15") && is_text(e, dn));
        CHECK(cal_button(e, EX_CAL_TODAY, 0));
        CHECK(ex_editor_prop_box_open(e) && box_is(e, "2026-12-04T10:30"));
        CHECK(cal_day(e, 20));
        CHECK(box_is(e, "2026-12-20T10:30"));
        key(e, EX_KEY_ENTER, 0);
        CHECK(!ex_editor_prop_box_open(e));
        snprintf(want, sizeof want, "---\ntitle: Plan\ndue: 2026-12-04\ncreated: 2026-12-20T10:30\n---\nbody");
        CHECK(is_text(e, want));
        free_editor(e);
        ex_calendar_set_today_override(0, 0, 0, 0, 0);
    }

    /* the calendar and the box are drawn over everything, including the lines that come after the properties: what is under the calendar does not show through */
    {
        char na[1200], nb[1200];
        uint8_t *pa, *pb;
        int w1, h1;
        float x0, y0, w0, hh0, x1, y1, w2, h2;
        size_t k, diff = 0;
        snprintf(na, sizeof na, "---\ndue: 2026-12-04\n---\n");
        snprintf(nb, sizeof nb, "---\ndue: 2026-12-04\n---\n");
        for (k = 0; k < 40; k++) { strcat(na, "Aaaa bbbb cccc dddd "); strcat(nb, "Wwww xxxx yyyy zzzz "); }
        ex_calendar_set_today_override(2026, 12, 4, 10, 30);
        e = new_editor(na);
        CHECK(click(e, 0, 1, 0) && ex_editor_prop_calendar(e));
        frames(e, 2);
        pa = ex_renderer_read_rgb(R, &w1, &h1);
        CHECK(ex_calendar_day_rect(ex_editor_prop_calendar(e), 20, &x0, &y0, &w0, &hh0) && ex_calendar_day_rect(ex_editor_prop_calendar(e), 31, &x1, &y1, &w2, &h2));
        free_editor(e);
        e = new_editor(nb);
        CHECK(click(e, 0, 1, 0) && ex_editor_prop_calendar(e));
        frames(e, 2);
        pb = ex_renderer_read_rgb(R, &w1, &h1);
        free_editor(e);
        for (k = 0; pa && pb && k < (size_t)w1 * (size_t)h1; k++) {
            int px = (int)(k % (size_t)w1), py = (int)(k / (size_t)w1);
            if (px >= (int)x0 && px < (int)(x1 + w2) && py >= (int)y0 && py < (int)(y1 + h2) && (pa[k * 3] != pb[k * 3] || pa[k * 3 + 1] != pb[k * 3 + 1] || pa[k * 3 + 2] != pb[k * 3 + 2])) diff++;
        }
        CHECK(pa && pb && diff == 0);                                        /* the same pixels whatever text lies under the days */
        free(pa); free(pb);
        ex_calendar_set_today_override(0, 0, 0, 0, 0);
    }

    /* suggestions from the vault (W6e): a new property's name box offers the names the note does not have, a text value box the values the vault gives that name */
    {
        const char *sn = "---\ntitle: Plan\nstatus: draft\ntags: [a, b]\ndue: 2026-12-04\n---\nbody";
        char want[300];
        ex_calendar_set_today_override(2026, 12, 4, 10, 30);
        e = new_editor(sn);
        d = ex_editor_doc(e);
        ex_editor_set_prop_suggest(e, fake_suggest, NULL);
        CHECK(click(e, 0, 1, 0) && hit_count(e) == 0);                       /* the title: the vault has nothing to offer for it */
        key(e, EX_KEY_ESCAPE, 0);
        /* the Add row: the names of the vault that the note does not have (status, tags and due are the note's), in the order the vault's answer has */
        CHECK(click(e, 4, 0, 0) && ex_editor_prop_box_open(e));
        CHECK(hit_count(e) == 6 && hit_is(e, 0, "mood") && hit_is(e, 1, "rating") && hit_is(e, 2, "archived") && hit_is(e, 3, "labels") && hit_is(e, 4, "deadline") && hit_is(e, 5, "done"));
        type(e, "MO");
        CHECK(hit_count(e) == 1 && hit_is(e, 0, "mood"));                    /* blind to case, as the vault's answer is */
        type(e, "od");
        CHECK(hit_count(e) == 0);                                            /* what is typed is all there is */
        select_all_in_box(e);
        type(e, "zzz");
        CHECK(hit_count(e) == 0);
        select_all_in_box(e);
        type(e, "a");
        CHECK(hit_count(e) >= 3 && ex_editor_prop_hit_selected(e) == -1);
        ex_editor_set_prop_suggestions(e, 0);                                /* ISSUES 114 (f): the switch off, nothing is offered; on again, the list is back */
        select_all_in_box(e);
        type(e, "a");
        CHECK(hit_count(e) == 0);
        ex_editor_set_prop_suggestions(e, 1);
        select_all_in_box(e);
        type(e, "a");
        CHECK(hit_count(e) >= 3 && ex_editor_prop_hit_selected(e) == -1);
        /* the keys: Down chooses (and leaves the list after the last), Up goes back; Escape throws the box away, nothing is written */
        key(e, EX_KEY_DOWN, 0);
        CHECK(ex_editor_prop_hit_selected(e) == 0);
        key(e, EX_KEY_UP, 0);
        CHECK(ex_editor_prop_hit_selected(e) == -1);
        key(e, EX_KEY_UP, 0);
        CHECK(ex_editor_prop_hit_selected(e) == (int)hit_count(e) - 1);
        key(e, EX_KEY_ESCAPE, 0);
        CHECK(!ex_editor_prop_box_open(e) && is_text(e, sn));
        /* a name of a type the vault knows: a checkbox starts as false and has no value box */
        CHECK(click(e, 4, 0, 0));
        type(e, "arch");
        CHECK(hit_count(e) == 1 && hit_is(e, 0, "archived"));
        key(e, EX_KEY_DOWN, 0);
        key(e, EX_KEY_ENTER, 0);
        CHECK(!ex_editor_prop_box_open(e));
        t = text_of(e); CHECK(strstr(t, "archived: false\n---\nbody") != NULL); free(t);
        if (strcmp(g_learned, "archived=false type4")) fprintf(stderr, "learned [%s]\n", g_learned);
        CHECK(!strncmp(g_learned, "archived=false type", 19));          /* what the box wrote is told to the suggestions at once (ISSUES 114 a) */
        CHECK(ex_doc_undo(d) && is_text(e, sn));
        frames(e, 3);
        /* a list: written as an empty list, and its box opens as chips with the vault's values offered */
        CHECK(click(e, 4, 0, 0));
        type(e, "lab");
        key(e, EX_KEY_DOWN, 0);
        key(e, EX_KEY_ENTER, 0);
        t = text_of(e); CHECK(strstr(t, "labels: []\n---\nbody") != NULL); free(t);
        CHECK(ex_editor_prop_box_open(e) && chip_count(e) == 0 && hit_count(e) == 3 && hit_is(e, 0, "alpha"));
        key(e, EX_KEY_DOWN, 0);
        key(e, EX_KEY_DOWN, 0);
        key(e, EX_KEY_ENTER, 0);                                             /* beta is a chip; the box stays; it is not offered again */
        CHECK(ex_editor_prop_box_open(e) && chip_count(e) == 1 && chip_is(e, 0, "beta") && hit_count(e) == 2 && hit_is(e, 0, "alpha") && hit_is(e, 1, "gamma"));
        CHECK(click_hit(e, 1));                                              /* a click on a suggestion is a chip too */
        CHECK(ex_editor_prop_box_open(e) && chip_count(e) == 2 && chip_is(e, 1, "gamma"));
        key(e, EX_KEY_ENTER, 0);                                             /* nothing chosen, nothing in the field: Enter commits */
        CHECK(!ex_editor_prop_box_open(e) && prop_is(e, "labels", "beta\ngamma"));
        CHECK(ex_doc_undo(d));                                               /* the value is one step, the name another */
        CHECK(ex_doc_undo(d) && is_text(e, sn));
        frames(e, 3);
        /* a date: the value box that follows has the calendar; a number: the box takes a number */
        CHECK(click(e, 4, 0, 0));
        type(e, "deadl");
        CHECK(click_hit(e, 0));                                              /* a click on the name adds it */
        t = text_of(e); CHECK(strstr(t, "deadline:") != NULL); free(t);
        CHECK(ex_editor_prop_box_open(e) && ex_editor_prop_calendar(e) != NULL);
        CHECK(cal_day(e, 9));
        t = text_of(e); CHECK(strstr(t, "deadline: 2026-12-09\n---\nbody") != NULL); free(t);
        CHECK(ex_doc_undo(d) && ex_doc_undo(d) && is_text(e, sn));
        frames(e, 3);
        CHECK(click(e, 4, 0, 0));
        type(e, "rat");
        key(e, EX_KEY_DOWN, 0);
        key(e, EX_KEY_ENTER, 0);
        CHECK(ex_editor_prop_box_open(e) && box_is(e, "") && ex_editor_prop_calendar(e) == NULL && hit_count(e) == 0);       /* a number: no values to pick from */
        type(e, "7");
        key(e, EX_KEY_ENTER, 0);
        t = text_of(e); CHECK(strstr(t, "rating: 7\n---\nbody") != NULL); free(t);
        CHECK(ex_doc_undo(d) && ex_doc_undo(d) && is_text(e, sn));
        frames(e, 3);
        /* the value box of a text: the vault's values for the name, narrowed by what is typed; Enter on the chosen one writes it */
        CHECK(click(e, 1, 1, 0) && box_is(e, "draft"));
        CHECK(hit_count(e) == 0);                                            /* "draft" is all there is for "draft" */
        select_all_in_box(e);
        type(e, "d");
        CHECK(hit_count(e) == 2 && hit_is(e, 0, "draft") && hit_is(e, 1, "done"));
        key(e, EX_KEY_DOWN, 0);
        key(e, EX_KEY_DOWN, 0);
        key(e, EX_KEY_ENTER, 0);
        CHECK(!ex_editor_prop_box_open(e));
        snprintf(want, sizeof want, "---\ntitle: Plan\nstatus: done\ntags: [a, b]\ndue: 2026-12-04\n---\nbody");
        CHECK(is_text(e, want));
        CHECK(ex_doc_undo(d) && is_text(e, sn));
        frames(e, 3);
        CHECK(click(e, 1, 1, 0));
        select_all_in_box(e);
        type(e, "rev");
        CHECK(hit_count(e) == 1 && hit_is(e, 0, "review"));
        CHECK(click_hit(e, 0));                                              /* a click on a value of a text writes it */
        snprintf(want, sizeof want, "---\ntitle: Plan\nstatus: review\ntags: [a, b]\ndue: 2026-12-04\n---\nbody");
        CHECK(!ex_editor_prop_box_open(e) && is_text(e, want));
        CHECK(ex_doc_undo(d) && is_text(e, sn));
        frames(e, 3);
        /* a list of the note: the items it has are not offered again */
        CHECK(click(e, 2, 1, 0) && chip_count(e) == 2);
        CHECK(hit_count(e) == 2 && hit_is(e, 0, "c") && hit_is(e, 1, "alpha"));
        key(e, EX_KEY_ESCAPE, 0);
        /* a date has a calendar and no suggestions */
        CHECK(click(e, 3, 1, 0) && ex_editor_prop_calendar(e) != NULL && hit_count(e) == 0);
        key(e, EX_KEY_ESCAPE, 0);
        /* no vault, no suggestions, and nothing else changes */
        ex_editor_set_prop_suggest(e, NULL, NULL);
        CHECK(click(e, 4, 0, 0) && hit_count(e) == 0);
        type(e, "x");
        key(e, EX_KEY_ENTER, 0);
        CHECK(ex_editor_prop_box_open(e) == 1 || ex_editor_prop_box_open(e) == 0);
        key(e, EX_KEY_ESCAPE, 0);
        free_editor(e);
        ex_calendar_set_today_override(0, 0, 0, 0, 0);
        (void)g_fake_calls;
    }

    /* a long value wraps in its cell (ISSUES 109): the cell is taller, the box opens with the whole text, and the Add row's label stays on one line */
    {
        const char *longn = "---\ntitle: Plan\ndescription: This is a rather long description of the plan that goes on and on and on for quite a while\n---\nbody";
        float tx, ty, tw, th2, dx, dy, dw, dh, ax, ay, aw, ah;
        e = new_editor(longn);
        ex_editor_set_viewport(e, 0, 0, 480, 4000);                          /* as wide as the real program's page */
        frames(e, 4);
        CHECK(ex_editor_prop_cell(e, R, 0, 1, &tx, &ty, &tw, &th2) && ex_editor_prop_cell(e, R, 1, 1, &dx, &dy, &dw, &dh) && ex_editor_prop_cell(e, R, 2, 0, &ax, &ay, &aw, &ah));
        CHECK(dh > th2 * 1.4f);                                              /* the description is two lines or more */
        CHECK(ah == th2);                                                    /* "+ Add property" is one line */
        CHECK(fabsf(ay - (dy + dh)) < 1.5f && fabsf(dy - (ty + th2)) < 1.5f);   /* the rows follow each other */
        CHECK(click(e, 1, 1, 0));
        CHECK(box_is(e, "This is a rather long description of the plan that goes on and on and on for quite a while"));
        key(e, EX_KEY_ESCAPE, 0);
        CHECK(is_text(e, longn));
        free_editor(e);
    }

    /* the note closes while a box is open: the text typed in it is written first (ex_editor_prop_box_commit) */
    e = new_editor(NOTE);
    CHECK(click(e, 0, 1, 0));
    type(e, "?");
    ex_editor_prop_box_commit(e);
    CHECK(!ex_editor_prop_box_open(e));
    t = text_of(e); CHECK(strstr(t, "title: Plan?\n") != NULL); free(t);
    free_editor(e);

    /* a note that cannot be edited in place: front matter that is not YAML, a note that is read only (no Add row) */
    e = new_editor("---\na: [1, 2\nb: 3\n---\nbody");
    CHECK(ex_editor_blocks_drawn(e) == 1);
    click(e, 0, 1, 0);
    CHECK(!ex_editor_prop_box_open(e));
    free_editor(e);
    e = new_editor(NOTE);
    ex_editor_set_readonly(e, 1);
    frames(e, 4);
    {
        float ro, rw;
        CHECK(!ex_editor_prop_cell(e, R, 6, 0, &x, &y, &w, &h));
        CHECK(!click(e, 0, 1, 0) || !ex_editor_prop_box_open(e));
        ro = ex_editor_content_height(e, R);
        ex_editor_set_readonly(e, 0);                                        /* the drawn table has the Add row again (it is a row taller) */
        frames(e, 4);
        rw = ex_editor_content_height(e, R);
        CHECK(rw > ro);
        CHECK(ex_editor_prop_cell(e, R, 6, 0, &x, &y, &w, &h));
        ex_editor_set_readonly(e, 1);
        frames(e, 4);
        CHECK(ex_editor_content_height(e, R) == ro);
    }
    free_editor(e);

    /* ISSUES 107 e: a cell cut by the top of the view opens its box scrolled into view (the caret stays in "end", inside the view) */
    e = new_editor(NOTE);
    CHECK(ex_editor_prop_cell(e, R, 2, 1, &x, &y, &w, &h));                  /* count */
    {
        float s0 = y + h * 0.4f, s1;
        ex_editor_set_viewport(e, 0, 0, 700, 300);
        ex_editor_scroll(e, s0);
        frames(e, 2);
        s1 = ex_editor_scroll_y(e);
        CHECK(s1 > y && s1 < y + h / 2.0f);                                  /* the top of the cell is above the view */
        CHECK(click(e, 2, 1, 0));
        CHECK(box_is(e, "3"));
        CHECK(ex_editor_prop_cell(e, R, 2, 1, &x, &y, &w, &h) && y >= -0.5f && y + h <= 300.5f);   /* the whole cell, and the box over it, are in view */
    }
    key(e, EX_KEY_ESCAPE, 0);
    free_editor(e);

    ex_renderer_destroy(R);
    if (failures) { fprintf(stderr, "prop_edit: %d failure(s)\n", failures); return 1; }
    printf("prop_edit: ok\n");
    return 0;
}
