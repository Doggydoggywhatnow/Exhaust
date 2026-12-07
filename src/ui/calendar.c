/* A month calendar (W6d): see include/exhaust_calendar.h. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "exhaust_calendar.h"
#include "exhaust_datefmt.h"
#include "exhaust_ui.h"

struct ExCalendar {
    int sy, sm, sd;                 /* the selected day; sy == 0: none */
    int vy, vm;                     /* the month shown */
    int week_start;                 /* 0 Sunday .. 6 Saturday */
    unsigned long marks;
    int months;                     /* 1: the twelve months of the year vm.. shown, to pick one (the title was pressed; ISSUES 110 b) */
    int hover;                      /* what the pointer is over (ISSUES 110 c): 0 nothing, 1 + cell (0..41), 100 + month (0..11), 200 previous, 201 next, 202 title, 203 Today, 204 Clear */
    int placed;                     /* the last draw: where the calendar stands and the text size it used */
    float ox, oy, em;
};

static int g_ty, g_tm, g_td, g_th, g_tmin;                 /* the override of today (g_ty == 0: the system's clock) */
void ex_calendar_set_today_override(int year, int month, int day, int hour, int minute) { g_ty = year; g_tm = month; g_td = day; g_th = hour; g_tmin = minute; }
void ex_calendar_today(int *year, int *month, int *day, int *hour, int *minute) {
    int y = 1970, m = 1, d = 1, h = 0, mi = 0;
    if (g_ty) { y = g_ty; m = g_tm; d = g_td; h = g_th; mi = g_tmin; }
    else {
        SDL_Time now;
        SDL_DateTime dt;
        if (SDL_GetCurrentTime(&now) && SDL_TimeToDateTime(now, &dt, true)) { y = dt.year; m = dt.month; d = dt.day; h = dt.hour; mi = dt.minute; }
    }
    if (year) *year = y;
    if (month) *month = m;
    if (day) *day = d;
    if (hour) *hour = h;
    if (minute) *minute = mi;
}

ExCalendar *ex_calendar_create(void) {
    ExCalendar *c = calloc(1, sizeof *c);
    int y, m;
    if (!c) return NULL;
    ex_calendar_today(&y, &m, NULL, NULL, NULL);
    c->vy = y; c->vm = m;
    return c;
}
void ex_calendar_free(ExCalendar *c) { free(c); }

void ex_calendar_set_month(ExCalendar *c, int year, int month) {
    if (!c) return;
    c->vy = year + (month - 1 >= 0 ? (month - 1) / 12 : -((12 - month) / 12));
    c->vm = ((month - 1) % 12 + 12) % 12 + 1;
}
void ex_calendar_month(const ExCalendar *c, int *year, int *month) { if (year) *year = c->vy; if (month) *month = c->vm; }
void ex_calendar_set_selected(ExCalendar *c, int year, int month, int day) {
    if (!c) return;
    if (year <= 0 || month < 1 || month > 12 || day < 1 || day > ex_days_in_month(year, month)) { c->sy = c->sm = c->sd = 0; return; }
    c->sy = year; c->sm = month; c->sd = day;
    c->vy = year; c->vm = month;
    c->months = 0;
}
int ex_calendar_selected(const ExCalendar *c, int *year, int *month, int *day) {
    if (!c || !c->sy) return 0;
    if (year) *year = c->sy;
    if (month) *month = c->sm;
    if (day) *day = c->sd;
    return 1;
}
void ex_calendar_set_week_start(ExCalendar *c, int weekday) { if (c) c->week_start = ((weekday % 7) + 7) % 7; }
void ex_calendar_set_marks(ExCalendar *c, unsigned long mask) { if (c) c->marks = mask; }

void ex_calendar_move(ExCalendar *c, int days, int months) {
    int y, m, d;
    int64_t t, yy;
    int mm;
    if (!c) return;
    if (c->sy) { y = c->sy; m = c->sm; d = c->sd; } else ex_calendar_today(&y, &m, &d, NULL, NULL);
    if (days) {
        int64_t n = ex_days_from_civil(y, m, d) + days;
        int64_t ny;
        ex_civil_from_days(n, &ny, &m, &d);
        y = (int)ny;
    }
    if (months) {
        t = (int64_t)y * 12 + (m - 1) + months;
        yy = t >= 0 ? t / 12 : -((11 - t) / 12);
        mm = (int)(t - yy * 12) + 1;
        y = (int)yy; m = mm;
        if (d > ex_days_in_month(y, m)) d = ex_days_in_month(y, m);
    }
    ex_calendar_set_selected(c, y, m, d);
}

/* ---- geometry, in ems of the text size: the same numbers give the size, the drawing and the press ---- */
#define PAD 0.6f
#define CELL_W 2.3f
#define ROW_H 1.9f
#define HEAD_H 2.2f
#define WDAY_H 1.6f
#define FOOT_H 2.4f
#define ARROW_W 2.2f
#define TODAY_W 4.4f
#define CLEAR_W 3.8f

static float scale_of(const ExRenderer *r) { return ex_renderer_scale((ExRenderer *)r); }
void ex_calendar_size(const ExCalendar *c, const ExRenderer *r, float size, float *w, float *h) {
    float em = size * scale_of(r);
    (void)c;
    if (w) *w = (2.0f * PAD + 7.0f * CELL_W) * em;
    if (h) *h = (2.0f * PAD + HEAD_H + WDAY_H + 6.0f * ROW_H + FOOT_H) * em;
}

typedef struct Rect { float x, y, w, h; } Rect;
static Rect prev_rect(const ExCalendar *c) { Rect q; q.x = c->ox + PAD * c->em; q.y = c->oy + PAD * c->em; q.w = ARROW_W * c->em; q.h = HEAD_H * c->em; return q; }
static Rect next_rect(const ExCalendar *c) { Rect q; q.w = ARROW_W * c->em; q.x = c->ox + (PAD + 7.0f * CELL_W) * c->em - q.w; q.y = c->oy + PAD * c->em; q.h = HEAD_H * c->em; return q; }
static Rect cell_rect(const ExCalendar *c, int row, int col) {
    Rect q;
    q.x = c->ox + (PAD + (float)col * CELL_W) * c->em;
    q.y = c->oy + (PAD + HEAD_H + WDAY_H + (float)row * ROW_H) * c->em;
    q.w = CELL_W * c->em; q.h = ROW_H * c->em;
    return q;
}
static Rect today_rect(const ExCalendar *c) { Rect q; q.x = c->ox + PAD * c->em; q.y = c->oy + (PAD + HEAD_H + WDAY_H + 6.0f * ROW_H + 0.3f) * c->em; q.w = TODAY_W * c->em; q.h = (FOOT_H - 0.6f) * c->em; return q; }
static Rect clear_rect(const ExCalendar *c) { Rect q = today_rect(c); q.w = CLEAR_W * c->em; q.x = c->ox + (PAD + 7.0f * CELL_W) * c->em - q.w; return q; }
static Rect title_rect(const ExCalendar *c) { Rect q = prev_rect(c); q.x += ARROW_W * c->em; q.w = (7.0f * CELL_W - 2.0f * ARROW_W) * c->em; return q; }
/* A month in the year view: four rows of three over the weekday names and the grid. */
static Rect month_rect(const ExCalendar *c, int i) {
    Rect q;
    float top = c->oy + (PAD + HEAD_H) * c->em, h = (WDAY_H + 6.0f * ROW_H) * c->em;
    q.w = 7.0f * CELL_W * c->em / 3.0f; q.h = h / 4.0f;
    q.x = c->ox + PAD * c->em + (float)(i % 3) * q.w; q.y = top + (float)(i / 3) * q.h;
    return q;
}
static int in_rect(Rect q, float x, float y) { return x >= q.x && x < q.x + q.w && y >= q.y && y < q.y + q.h; }

/* The day of the cell at (row, col) of the grid of the month shown: its date. */
static void cell_date(const ExCalendar *c, int row, int col, int *y, int *m, int *d) {
    int64_t first = ex_days_from_civil(c->vy, c->vm, 1), start, yy;
    int wd = (int)((first % 7 + 11) % 7), lead = ((wd - c->week_start) % 7 + 7) % 7;
    start = first - lead;
    ex_civil_from_days(start + row * 7 + col, &yy, m, d);
    *y = (int)yy;
}

static int in_rect(Rect q, float x, float y);
/* What is at (x, y), in the codes of `hover`. */
static int hit(const ExCalendar *c, float x, float y) {
    int row, col, i;
    if (in_rect(prev_rect(c), x, y)) return 200;
    if (in_rect(next_rect(c), x, y)) return 201;
    if (in_rect(title_rect(c), x, y)) return 202;
    if (in_rect(today_rect(c), x, y)) return 203;
    if (in_rect(clear_rect(c), x, y)) return 204;
    if (c->months) { for (i = 0; i < 12; i++) if (in_rect(month_rect(c, i), x, y)) return 100 + i; return 0; }
    for (row = 0; row < 6; row++) for (col = 0; col < 7; col++) if (in_rect(cell_rect(c, row, col), x, y)) return 1 + row * 7 + col;
    return 0;
}

int ex_calendar_hover(ExCalendar *c, float x, float y, int inside) {
    int h;
    if (!c || !c->placed) return 0;
    h = inside ? hit(c, x, y) : 0;
    if (h == c->hover) return 0;
    c->hover = h;
    return 1;
}
int ex_calendar_showing_months(const ExCalendar *c) { return c && c->months; }

int ex_calendar_contains(const ExCalendar *c, float x, float y) {
    float w, h;
    if (!c || !c->placed) return 0;
    w = (2.0f * PAD + 7.0f * CELL_W) * c->em; h = (2.0f * PAD + HEAD_H + WDAY_H + 6.0f * ROW_H + FOOT_H) * c->em;
    return x >= c->ox && x < c->ox + w && y >= c->oy && y < c->oy + h;
}

ExCalEvent ex_calendar_press(ExCalendar *c, float x, float y, int *year, int *month, int *day) {
    int row, col;
    if (!c || !c->placed) return EX_CAL_NONE;
    if (in_rect(prev_rect(c), x, y)) { ex_calendar_set_month(c, c->vy - (c->months ? 1 : 0), c->vm - (c->months ? 0 : 1)); return EX_CAL_MONTH; }     /* a year at a time in the year view */
    if (in_rect(next_rect(c), x, y)) { ex_calendar_set_month(c, c->vy + (c->months ? 1 : 0), c->vm + (c->months ? 0 : 1)); return EX_CAL_MONTH; }
    if (in_rect(title_rect(c), x, y)) { c->months = !c->months; return EX_CAL_MONTH; }         /* the title opens the twelve months, and closes them again */
    if (c->months) {
        int i;
        for (i = 0; i < 12; i++) if (in_rect(month_rect(c, i), x, y)) { c->vm = i + 1; c->months = 0; return EX_CAL_MONTH; }
        if (!in_rect(today_rect(c), x, y) && !in_rect(clear_rect(c), x, y)) return EX_CAL_NONE;
    }
    if (in_rect(today_rect(c), x, y)) {
        int ty, tm, td;
        ex_calendar_today(&ty, &tm, &td, NULL, NULL);
        ex_calendar_set_selected(c, ty, tm, td);
        if (year) *year = ty;
        if (month) *month = tm;
        if (day) *day = td;
        return EX_CAL_TODAY;
    }
    if (in_rect(clear_rect(c), x, y)) { c->sy = c->sm = c->sd = 0; return EX_CAL_CLEAR; }
    for (row = 0; row < 6; row++)
        for (col = 0; col < 7; col++)
            if (in_rect(cell_rect(c, row, col), x, y)) {
                int py, pm, pd;
                cell_date(c, row, col, &py, &pm, &pd);
                ex_calendar_set_selected(c, py, pm, pd);
                if (year) *year = py;
                if (month) *month = pm;
                if (day) *day = pd;
                return EX_CAL_PICK;
            }
    return EX_CAL_NONE;
}

int ex_calendar_day_rect(const ExCalendar *c, int day, float *x, float *y, float *w, float *h) {
    int row, col;
    if (!c || !c->placed || day < 1 || day > ex_days_in_month(c->vy, c->vm)) return 0;
    for (row = 0; row < 6; row++)
        for (col = 0; col < 7; col++) {
            int py, pm, pd;
            cell_date(c, row, col, &py, &pm, &pd);
            if (py == c->vy && pm == c->vm && pd == day) {
                Rect q = cell_rect(c, row, col);
                if (x) *x = q.x;
                if (y) *y = q.y;
                if (w) *w = q.w;
                if (h) *h = q.h;
                return 1;
            }
        }
    return 0;
}

int ex_calendar_button_rect(const ExCalendar *c, ExCalEvent which, int next, float *x, float *y, float *w, float *h) {
    Rect q;
    if (!c || !c->placed) return 0;
    if (which == EX_CAL_MONTH) q = next == 2 ? title_rect(c) : next >= 100 && next < 112 ? month_rect(c, next - 100) : next ? next_rect(c) : prev_rect(c);
    else if (which == EX_CAL_TODAY) q = today_rect(c);
    else if (which == EX_CAL_CLEAR) q = clear_rect(c);
    else return 0;
    if (x) *x = q.x;
    if (y) *y = q.y;
    if (w) *w = q.w;
    if (h) *h = q.h;
    return 1;
}

/* ---- drawing ---- */
static const char *MONTHS[12] = { "January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December" };
static const char *WDAYS[7] = { "Su", "Mo", "Tu", "We", "Th", "Fr", "Sa" };

static void text_centered(ExRenderer *r, ExFont *font, float size, Rect q, const char *s, ExColor col) {
    ExFontMetrics m;
    float w = ex_text_measure(r, font, size, s, strlen(s)), ty = q.y + q.h / 2.0f;
    if (ex_text_metrics(r, font, size, &m) == 0) ty = q.y + (q.h - (float)m.line_height) / 2.0f;
    ex_text_draw(r, font, size, q.x + (q.w - w) / 2.0f, ty, s, strlen(s), col);
}

void ex_calendar_draw(ExCalendar *c, ExRenderer *r, const ExTheme *t, ExFont *font, float size, float x, float y) {
    float w, h, em = size * scale_of(r);
    int row, col, ty, tm, td;
    char buf[64];
    Rect q;
    ExColor text = ex_theme_color(t, EX_COLOR_TEXT), muted = ex_theme_color(t, EX_COLOR_TEXT_MUTED), faint = ex_theme_color(t, EX_COLOR_TEXT_FAINT);
    ExColor accent = ex_theme_color(t, EX_COLOR_ACCENT), bg = ex_theme_color(t, EX_COLOR_BACKGROUND), hover = ex_theme_color(t, EX_COLOR_SURFACE_HOVER);
    if (!c || !font) return;
    c->ox = x; c->oy = y; c->em = em; c->placed = 1;
    ex_calendar_size(c, r, size, &w, &h);
    ex_calendar_today(&ty, &tm, &td, NULL, NULL);
    ex_fill_round_rect(r, x, y, w, h, 0.5f * em, ex_theme_color(t, EX_COLOR_SURFACE));
    ex_stroke_round_rect(r, x, y, w, h, 0.5f * em, (float)ex_px(r, 1), ex_theme_color(t, EX_COLOR_BORDER));
    /* the month and the arrows; the pointer's item is lit */
    if (c->hover >= 200 && c->hover <= 202) { q = c->hover == 200 ? prev_rect(c) : c->hover == 201 ? next_rect(c) : title_rect(c); ex_fill_round_rect(r, q.x, q.y + 0.2f * em, q.w, q.h - 0.4f * em, 0.4f * em, hover); }
    q = prev_rect(c); ex_icon_draw(r, EX_ICON_ARROW_LEFT, q.x + (q.w - 1.1f * em) / 2.0f, q.y + (q.h - 1.1f * em) / 2.0f, 1.1f * em, 1.1f * em, muted);
    q = next_rect(c); ex_icon_draw(r, EX_ICON_ARROW_RIGHT, q.x + (q.w - 1.1f * em) / 2.0f, q.y + (q.h - 1.1f * em) / 2.0f, 1.1f * em, 1.1f * em, muted);
    q.x = c->ox + (PAD + ARROW_W) * em; q.w = (7.0f * CELL_W - 2.0f * ARROW_W) * em;
    if (c->months) snprintf(buf, sizeof buf, "%d", c->vy); else snprintf(buf, sizeof buf, "%s %d", MONTHS[(c->vm - 1) % 12], c->vy);
    text_centered(r, font, size, q, buf, text);
    if (c->months) {                                                         /* the year view: the twelve months, the one shown ringed, the selected one filled */
        int i;
        for (i = 0; i < 12; i++) {
            Rect mq = month_rect(c, i);
            float ix = 0.25f * em, iy = 0.35f * em;
            int sel = c->sy && c->sy == c->vy && c->sm == i + 1, cur = c->vm == i + 1;
            char mn[4];
            if (sel) ex_fill_round_rect(r, mq.x + ix, mq.y + iy, mq.w - 2 * ix, mq.h - 2 * iy, 0.5f * em, accent);
            else if (c->hover == 100 + i) ex_fill_round_rect(r, mq.x + ix, mq.y + iy, mq.w - 2 * ix, mq.h - 2 * iy, 0.5f * em, hover);
            if (cur && !sel) ex_stroke_round_rect(r, mq.x + ix, mq.y + iy, mq.w - 2 * ix, mq.h - 2 * iy, 0.5f * em, (float)ex_px(r, 1.5f), accent);
            memcpy(mn, MONTHS[i], 3); mn[3] = 0;
            text_centered(r, font, size, mq, mn, sel ? bg : text);
        }
        goto foot;
    }
    /* the names of the days of the week */
    for (col = 0; col < 7; col++) {
        Rect cq = cell_rect(c, 0, col);
        cq.y = c->oy + (PAD + HEAD_H) * em; cq.h = WDAY_H * em;
        text_centered(r, font, size * 0.8f, cq, WDAYS[(c->week_start + col) % 7], muted);
    }
    /* the days */
    for (row = 0; row < 6; row++)
        for (col = 0; col < 7; col++) {
            int py, pm, pd, sel, today, inmonth;
            Rect cq = cell_rect(c, row, col);
            float d2 = 1.7f * em, dx, dy2;
            cell_date(c, row, col, &py, &pm, &pd);
            inmonth = pm == c->vm && py == c->vy;
            sel = c->sy && py == c->sy && pm == c->sm && pd == c->sd;
            today = py == ty && pm == tm && pd == td;
            dx = cq.x + (cq.w - d2) / 2.0f; dy2 = cq.y + (cq.h - d2) / 2.0f;
            if (sel) ex_fill_round_rect(r, dx, dy2, d2, d2, d2 / 2.0f, accent);
            else if (c->hover == 1 + row * 7 + col) ex_fill_round_rect(r, dx, dy2, d2, d2, d2 / 2.0f, hover);
            if (sel) {}
            else if (today) ex_stroke_round_rect(r, dx, dy2, d2, d2, d2 / 2.0f, (float)ex_px(r, 1.5f), accent);
            snprintf(buf, sizeof buf, "%d", pd);
            text_centered(r, font, size, cq, buf, sel ? bg : inmonth ? text : faint);
            if (inmonth && !sel && pd <= 32 && (c->marks >> (pd - 1) & 1ul)) {      /* a dot under a day that has something in it */
                float dd = 0.28f * em;
                ex_fill_round_rect(r, cq.x + (cq.w - dd) / 2.0f, cq.y + cq.h - 0.32f * em, dd, dd, dd / 2.0f, accent);
            }
        }
foot:
    /* Today and Clear (the one under the pointer a step lighter) */
    q = today_rect(c); ex_fill_round_rect(r, q.x, q.y, q.w, q.h, 0.4f * em, c->hover == 203 ? ex_theme_color(t, EX_COLOR_BORDER) : hover); text_centered(r, font, size * 0.9f, q, "Today", text);
    q = clear_rect(c); ex_fill_round_rect(r, q.x, q.y, q.w, q.h, 0.4f * em, c->hover == 204 ? ex_theme_color(t, EX_COLOR_BORDER) : hover); text_centered(r, font, size * 0.9f, q, "Clear", text);
}
