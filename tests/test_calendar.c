/* calendar: the month calendar of W6d (include/exhaust_calendar.h): where the days of a month stand for either first day of the week, what a press on a day, an arrow,
 * Today or Clear does, moving the selected day (across months and years, a leap day, the last day of a shorter month) and the marks. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "exhaust_calendar.h"
#include "exhaust_render.h"
#include "exhaust_text.h"
#include "exhaust_theme.h"

static int failures;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

static ExRenderer *R;
static ExTheme TH;
static ExFont *F;
static void draw(ExCalendar *c) { ex_renderer_clear(R, ex_theme_color(&TH, EX_COLOR_BACKGROUND)); ex_calendar_draw(c, R, &TH, F, 16.0f, 20.0f, 30.0f); }
static int sel_is(ExCalendar *c, int y, int m, int d) { int a, b, e; return ex_calendar_selected(c, &a, &b, &e) && a == y && b == m && e == d; }
static ExCalEvent click_day(ExCalendar *c, int day, int *y, int *m, int *d) {
    float x, yy, w, h;
    if (!ex_calendar_day_rect(c, day, &x, &yy, &w, &h)) return EX_CAL_NONE;
    return ex_calendar_press(c, x + w / 2.0f, yy + h / 2.0f, y, m, d);
}
static ExCalEvent click_button(ExCalendar *c, ExCalEvent which, int next, int *y, int *m, int *d) {
    float x, yy, w, h;
    if (!ex_calendar_button_rect(c, which, next, &x, &yy, &w, &h)) return EX_CAL_NONE;
    return ex_calendar_press(c, x + w / 2.0f, yy + h / 2.0f, y, m, d);
}

int main(void) {
    ExCalendar *c;
    int y = 0, m = 0, d = 0, vy, vm;
    float x1, y1, w1, h1, x4, y4, w4, h4, cw, ch;

    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    SDL_SetHint(SDL_HINT_RENDER_DRIVER, "software");
    R = ex_renderer_create("calendar", 800, 600);
    if (!R) return 1;
    ex_theme_init_builtin(&TH, EX_THEME_DARK);
    F = ex_font_builtin(ex_renderer_fonts(R), EX_FONT_UI_REGULAR);
    ex_calendar_set_today_override(2026, 12, 4, 10, 30);

    c = ex_calendar_create();
    CHECK(c != NULL);
    ex_calendar_month(c, &vy, &vm);
    CHECK(vy == 2026 && vm == 12);                                            /* the month of today */
    draw(c);
    CHECK(ex_calendar_contains(c, 25.0f, 35.0f) && !ex_calendar_contains(c, 5.0f, 5.0f));
    ex_calendar_size(c, R, 16.0f, &cw, &ch);
    CHECK(cw > 200.0f && ch > cw * 0.9f);

    /* 1 December 2026 was a Tuesday: the third column when weeks start on Sunday, the second when they start on Monday; the 4th is a Friday */
    CHECK(ex_calendar_day_rect(c, 1, &x1, &y1, &w1, &h1) && ex_calendar_day_rect(c, 4, &x4, &y4, &w4, &h4));
    CHECK(y1 == y4 && x4 - x1 > 2.9f * w1 && x4 - x1 < 3.1f * w1);          /* the same row, three columns on */
    CHECK(x1 - 20.0f > 1.9f * w1 && x1 - 20.0f < 2.9f * w1);                 /* column 2: two cells in from the left edge, plus the padding */
    CHECK(!ex_calendar_day_rect(c, 32, NULL, NULL, NULL, NULL) && !ex_calendar_day_rect(c, 0, NULL, NULL, NULL, NULL));
    ex_calendar_set_week_start(c, 1);
    draw(c);
    CHECK(ex_calendar_day_rect(c, 1, &x1, &y1, &w1, &h1) && x1 - 20.0f > 0.9f * w1 && x1 - 20.0f < 1.9f * w1);
    ex_calendar_set_week_start(c, 0);
    draw(c);

    /* a press on a day selects it and says which */
    CHECK(click_day(c, 9, &y, &m, &d) == EX_CAL_PICK && y == 2026 && m == 12 && d == 9 && sel_is(c, 2026, 12, 9));
    /* the arrows change the month shown, not the selected day; a year is carried */
    CHECK(click_button(c, EX_CAL_MONTH, 1, &y, &m, &d) == EX_CAL_MONTH);
    ex_calendar_month(c, &vy, &vm);
    CHECK(vy == 2027 && vm == 1 && sel_is(c, 2026, 12, 9));
    draw(c);
    CHECK(click_button(c, EX_CAL_MONTH, 0, &y, &m, &d) == EX_CAL_MONTH && click_button(c, EX_CAL_MONTH, 0, &y, &m, &d) == EX_CAL_MONTH);
    ex_calendar_month(c, &vy, &vm);
    CHECK(vy == 2026 && vm == 11);
    draw(c);
    /* a day of the month before or after the one shown is picked, and the month follows it */
    {
        float x, yy, w, h;
        ex_calendar_day_rect(c, 30, &x, &yy, &w, &h);                         /* 30 November 2026 was a Monday: the cell after it is 1 December */
        CHECK(ex_calendar_press(c, x + w * 1.5f, yy + h / 2.0f, &y, &m, &d) == EX_CAL_PICK && y == 2026 && m == 12 && d == 1);
        ex_calendar_month(c, &vy, &vm);
        CHECK(vy == 2026 && vm == 12);
    }
    draw(c);
    /* Today selects today (10:30 is for the caller to read), Clear selects nothing */
    CHECK(click_button(c, EX_CAL_TODAY, 0, &y, &m, &d) == EX_CAL_TODAY && y == 2026 && m == 12 && d == 4 && sel_is(c, 2026, 12, 4));
    {
        int hh = 0, mi = 0;
        ex_calendar_today(NULL, NULL, NULL, &hh, &mi);
        CHECK(hh == 10 && mi == 30);
    }
    CHECK(click_button(c, EX_CAL_CLEAR, 0, &y, &m, &d) == EX_CAL_CLEAR && !ex_calendar_selected(c, NULL, NULL, NULL));
    /* a press that is on nothing, and outside, does nothing */
    CHECK(ex_calendar_press(c, 20.0f + cw / 2.0f, 30.0f + 2.0f, &y, &m, &d) == EX_CAL_NONE);   /* the title of the month */
    CHECK(ex_calendar_press(c, 5.0f, 5.0f, &y, &m, &d) == EX_CAL_NONE);

    /* moving the selected day: from today when nothing is selected, across months and years, by weeks, by months */
    ex_calendar_set_selected(c, 0, 0, 0);
    ex_calendar_move(c, 1, 0);
    CHECK(sel_is(c, 2026, 12, 5));
    ex_calendar_move(c, 27, 0);
    CHECK(sel_is(c, 2027, 1, 1));
    ex_calendar_month(c, &vy, &vm);
    CHECK(vy == 2027 && vm == 1);                                             /* the month shown follows */
    ex_calendar_move(c, -7, 0);
    CHECK(sel_is(c, 2026, 12, 25));
    ex_calendar_set_selected(c, 2027, 1, 31);
    ex_calendar_move(c, 0, 1);
    CHECK(sel_is(c, 2027, 2, 28));                                            /* the last day of the shorter month */
    ex_calendar_move(c, 0, -2);
    CHECK(sel_is(c, 2026, 12, 28));
    ex_calendar_set_selected(c, 2028, 2, 29);
    ex_calendar_move(c, 0, 12);
    CHECK(sel_is(c, 2029, 2, 28));                                            /* a leap day a year on */
    ex_calendar_move(c, 1, 0);
    CHECK(sel_is(c, 2029, 3, 1));
    /* what cannot be a day selects none */
    ex_calendar_set_selected(c, 2027, 2, 29);
    CHECK(!ex_calendar_selected(c, NULL, NULL, NULL));
    ex_calendar_set_selected(c, 2026, 13, 1);
    CHECK(!ex_calendar_selected(c, NULL, NULL, NULL));

    /* marks: drawn without harm for any day; a month that is not shown has none */
    ex_calendar_set_marks(c, 0xFFFFFFFFul);
    ex_calendar_set_month(c, 2026, 2);
    draw(c);
    CHECK(ex_calendar_day_rect(c, 28, NULL, NULL, NULL, NULL) && !ex_calendar_day_rect(c, 29, NULL, NULL, NULL, NULL));   /* February 2026 has 28 days */
    ex_calendar_set_month(c, 2028, 2);
    draw(c);
    CHECK(ex_calendar_day_rect(c, 29, NULL, NULL, NULL, NULL));              /* and 2028 is a leap year */
    ex_calendar_set_month(c, 2026, 14);                                       /* a month out of range carries into the next year */
    ex_calendar_month(c, &vy, &vm);
    CHECK(vy == 2027 && vm == 2);

    ex_calendar_free(c);
    ex_calendar_set_today_override(0, 0, 0, 0, 0);
    ex_renderer_destroy(R);
    if (failures) { fprintf(stderr, "calendar: %d failure(s)\n", failures); return 1; }
    printf("calendar: ok\n");
    return 0;
}
