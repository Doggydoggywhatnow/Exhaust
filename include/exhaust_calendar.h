/* A month calendar (W6d): a grid of days with the month's name and two arrows, a Today and a Clear button, drawn with theme tokens in the editor's font. It knows
 * nothing about notes or properties: the date a property holds is chosen with it (src/ui/editor.c), and the daily notes' calendar (D7) is meant to use it too (`marks`
 * puts a dot under the days that have a note). Dates are year, month 1 to 12 and day 1 to 31 of the proleptic Gregorian calendar (include/exhaust_datefmt.h). */
#ifndef EXHAUST_CALENDAR_H
#define EXHAUST_CALENDAR_H
#include <stddef.h>

#include "exhaust_render.h"
#include "exhaust_text.h"
#include "exhaust_theme.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct ExCalendar ExCalendar;

typedef enum ExCalEvent {
    EX_CAL_NONE = 0,        /* the press hit nothing that does something (a blank, a weekday name, the header's text) */
    EX_CAL_PICK,            /* a day was picked: *y, *m, *d say which (a day of the month before or after the one shown is picked too, and the month changes to it) */
    EX_CAL_MONTH,           /* an arrow: the month shown changed */
    EX_CAL_TODAY,           /* the Today button: *y, *m, *d are today's date, and it is selected */
    EX_CAL_CLEAR            /* the Clear button: nothing is selected now */
} ExCalEvent;

ExCalendar *ex_calendar_create(void);
void ex_calendar_free(ExCalendar *c);

/* The selected day (year 0 selects none) and the month shown. Selecting a day shows its month. */
void ex_calendar_set_selected(ExCalendar *c, int year, int month, int day);
int ex_calendar_selected(const ExCalendar *c, int *year, int *month, int *day);          /* 0 if none */
void ex_calendar_set_month(ExCalendar *c, int year, int month);
void ex_calendar_month(const ExCalendar *c, int *year, int *month);
/* The first day of the week in the grid: 0 Sunday (the default) to 6 Saturday. */
void ex_calendar_set_week_start(ExCalendar *c, int weekday);
/* Days with something in them: bit d - 1 of `mask` is day d of the month shown; it is kept for that month only (call it again after a month change). */
void ex_calendar_set_marks(ExCalendar *c, unsigned long mask);
/* Moves the selected day (today if none is selected) by days, then by months (the day of the month is kept, or becomes the last day of a shorter month) and shows it.
 * For the keyboard: arrows are +-1 and +-7 days, Page Up and Page Down a month. */
void ex_calendar_move(ExCalendar *c, int days, int months);

/* Today's date and time on the system's clock, or what ex_calendar_set_today_override gave (a test, or a screenshot that must not change with the day). */
void ex_calendar_today(int *year, int *month, int *day, int *hour, int *minute);
void ex_calendar_set_today_override(int year, int month, int day, int hour, int minute);       /* year 0 puts the system's clock back */

/* Size in window pixels for the text size `size` (at 100% zoom, as ex_text_* take it), and drawing with its top left corner at (x, y). Drawing remembers where it put the
 * calendar: the press below and the rectangles are those of the last draw. */
void ex_calendar_size(const ExCalendar *c, const ExRenderer *r, float size, float *w, float *h);
void ex_calendar_draw(ExCalendar *c, ExRenderer *r, const ExTheme *t, ExFont *font, float size, float x, float y);
int ex_calendar_contains(const ExCalendar *c, float x, float y);
ExCalEvent ex_calendar_press(ExCalendar *c, float x, float y, int *year, int *month, int *day);
/* The title (the month and year) opens the year view: the twelve months of the year, the arrows a year at a time; a month shows its days again (EX_CAL_MONTH for each; ISSUES 110 b).
 * Selecting a day, or moving it from the keyboard, shows the days. */
int ex_calendar_showing_months(const ExCalendar *c);
/* The pointer is at (x, y) (inside 0: it left): what it is over is lit at the next draw. 1 if that changed and the calendar must be drawn again (ISSUES 110 c). */
int ex_calendar_hover(ExCalendar *c, float x, float y, int inside);

/* Where things are (window pixels, from the last draw), for tests and for screen readers. day: a day of the month shown (1 to 31). */
int ex_calendar_day_rect(const ExCalendar *c, int day, float *x, float *y, float *w, float *h);
int ex_calendar_button_rect(const ExCalendar *c, ExCalEvent which, int next, float *x, float *y, float *w, float *h);   /* EX_CAL_MONTH (next 0 previous, 1 next, 2 the title, 100 + i the month i of the year view), EX_CAL_TODAY, EX_CAL_CLEAR */

#ifdef __cplusplus
}
#endif
#endif
