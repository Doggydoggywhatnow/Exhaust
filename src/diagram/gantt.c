/* Mermaid gantt charts (6d-iii): `title`, `dateFormat YYYY-MM-DD` (the only format), `axisFormat` (the %Y %y %m %d %e %b %B %a %A %H %M %j codes), `section`,
 * and tasks `name : [done|active|crit|milestone,] [id,] [start,] end-or-duration` where the start is a date, `after id [id...]` or the end of the task before,
 * and the end is a date, a duration (30d 2w 6h 90m 1M 1y) or `until id`. Bars in the accent color (grey when done, red outline when critical), milestones
 * as diamonds, sections as bands, a date axis along the top. Excluded days (`excludes`) are read and ignored. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "diagram_internal.h"
#include "exhaust_datefmt.h"

typedef struct Task { char *name, *id, *sspec, *espec; int section, prev; double start, end; int done, active, crit, milestone, vert, has_start, has_end, manual_end; } Task;
typedef struct GC {
    ExDiagram *d; Task *t; int nt, cap; char **sec; int nsec; char *title, *axis, *datefmt, *tick;
    int ex_dow, inclusive, today_off, week_start, compact;   /* ex_dow: a bit for each weekday that is excluded (bit 0 Sunday); week_start: 0 Sunday .. 6 Saturday */
    double *exd; int nexd;                                    /* excluded dates (days since 1970) */
    double today;
} GC;

/* days since 1970-01-01 of a civil date, and back (Howard Hinnant's algorithms) */
static long days_from_civil(long y, unsigned m, unsigned d) {
    long era;
    unsigned yoe, doy, doe;
    y -= m <= 2;
    era = (y >= 0 ? y : y - 399) / 400;
    yoe = (unsigned)(y - era * 400);
    doy = (153 * (m + (m > 2 ? (unsigned)-3 : 9)) + 2) / 5 + d - 1;
    doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + (long)doe - 719468;
}
static void civil_from_days(long z, long *y, unsigned *m, unsigned *d) {
    long era;
    unsigned doe, yoe, doy, mp;
    z += 719468;
    era = (z >= 0 ? z : z - 146096) / 146097;
    doe = (unsigned)(z - era * 146097);
    yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    *y = (long)yoe + era * 400;
    doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    mp = (5 * doy + 2) / 153;
    *d = doy - (153 * mp + 2) / 5 + 1;
    *m = mp < 10 ? mp + 3 : mp - 9;
    *y += *m <= 2;
}

/* a date as days since 1970 (fractional: the time of day), read with the chart's dateFormat (Moment tokens; X and x are seconds and milliseconds since 1970) */
static int parse_date(const GC *c, const char *s, size_t n, double *out) {
    const char *fmt = c->datefmt ? c->datefmt : "YYYY-MM-DD";
    double ms;
    if (!strcmp(fmt, "X") || !strcmp(fmt, "x")) {
        char buf[32], *e;
        double v;
        if (n == 0 || n >= sizeof buf) return 0;
        memcpy(buf, s, n); buf[n] = 0;
        v = strtod(buf, &e);
        if (e == buf || *e) return 0;
        *out = fmt[0] == 'X' ? v / 86400.0 : v / 86400000.0;
        return 1;
    }
    if (ex_date_parse_format(s, n, fmt, 0, &ms) != 0) {
        int has_time = 0;                                   /* Mermaid's Moment also reads an ISO date that does not follow the format */
        if (ex_date_parse(s, n, 0, &ms, &has_time) != 0) return 0;
    }
    *out = ms / 86400000.0;
    return 1;
}

static int parse_duration(const char *s, size_t n, double *out) {
    char buf[32];
    char *e;
    double v;
    if (n < 2 || n >= sizeof buf) return 0;
    memcpy(buf, s, n); buf[n] = 0;
    v = strtod(buf, &e);
    if (e == buf || v < 0) return 0;
    if (!strcmp(e, "d") || !strcmp(e, "day") || !strcmp(e, "days")) *out = v;
    else if (!strcmp(e, "w") || !strcmp(e, "week") || !strcmp(e, "weeks")) *out = v * 7.0;
    else if (!strcmp(e, "h") || !strcmp(e, "hour") || !strcmp(e, "hours")) *out = v / 24.0;
    else if (!strcmp(e, "m") || !strcmp(e, "minute") || !strcmp(e, "minutes")) *out = v / 1440.0;
    else if (!strcmp(e, "s") || !strcmp(e, "second") || !strcmp(e, "seconds")) *out = v / 86400.0;
    else if (!strcmp(e, "ms") || !strcmp(e, "millisecond") || !strcmp(e, "milliseconds")) *out = v / 86400000.0;
    else if (!strcmp(e, "M") || !strcmp(e, "month") || !strcmp(e, "months")) *out = v * 30.436875;
    else if (!strcmp(e, "y") || !strcmp(e, "year") || !strcmp(e, "years")) *out = v * 365.2425;
    else return 0;
    return 1;
}

static int find_id(GC *c, const char *s, size_t n) {
    int i;
    for (i = 0; i < c->nt; i++) if (c->t[i].id && strlen(c->t[i].id) == n && !memcmp(c->t[i].id, s, n)) return i;
    return -1;
}

static void trim(const char **s, size_t *n) {
    while (*n && (**s == ' ' || **s == '\t')) { (*s)++; (*n)--; }
    while (*n && ((*s)[*n - 1] == ' ' || (*s)[*n - 1] == '\t')) (*n)--;
}

/* A task line `name : tags, id, start, end`; the start and the end are kept as text and worked out once every task is read (an `after` or an `until`
 * may name a task further down, as in Mermaid). */
static void add_task(GC *c, const char *s, size_t n) {
    const char *colon = memchr(s, ':', n), *parts[12];
    size_t plen[12], np = 0, i, k, left;
    Task t;
    const char *meta;
    size_t mlen;
    if (!colon) { dg_fail(c->d, "a task needs a colon: %.*s", (int)(n > 30 ? 30 : n), s); return; }
    memset(&t, 0, sizeof t);
    {
        const char *nm = s; size_t nl = (size_t)(colon - s);
        trim(&nm, &nl);
        t.name = dg_clean_label(nm, nl);
    }
    meta = colon + 1; mlen = n - (size_t)(colon + 1 - s);
    {   /* split the meta text at commas */
        size_t st = 0;
        for (i = 0; i <= mlen; i++) {
            if (i == mlen || meta[i] == ',') {
                if (np >= 12) { dg_fail(c->d, "too many parts in a task: %.*s", (int)(n > 30 ? 30 : n), s); free(t.name); return; }
                parts[np] = meta + st; plen[np] = i - st; trim(&parts[np], &plen[np]); np++;
                st = i + 1;
            }
        }
        while (np > 0 && plen[np - 1] == 0) np--;
    }
    for (k = 0; k < np; k++) {   /* tags */
        if (plen[k] == 4 && !strncmp(parts[k], "done", 4)) t.done = 1;
        else if (plen[k] == 6 && !strncmp(parts[k], "active", 6)) t.active = 1;
        else if (plen[k] == 4 && !strncmp(parts[k], "crit", 4)) t.crit = 1;
        else if (plen[k] == 9 && !strncmp(parts[k], "milestone", 9)) t.milestone = 1;
        else if (plen[k] == 4 && !strncmp(parts[k], "vert", 4)) t.vert = 1;
        else break;
    }
    left = np - k;
    if (left == 0) { dg_fail(c->d, "a task needs a start or an end: %.*s", (int)(n > 40 ? 40 : n), s); free(t.name); return; }
    if (left > 3) { dg_fail(c->d, "a task has at most an id, a start and an end: %.*s", (int)(n > 40 ? 40 : n), s); free(t.name); return; }
    if (left == 3) { t.id = dg_strndup(parts[k], plen[k]); k++; left--; }   /* as Mermaid: one part is the end, two the start and the end, three the id too */
    if (left >= 2) { t.sspec = dg_strndup(parts[k], plen[k]); k++; }
    t.espec = dg_strndup(parts[k], plen[k]);
    t.section = c->nsec - 1;
    t.prev = c->nt - 1;
    if (c->nt >= 300) { dg_fail(c->d, "more than 300 tasks"); free(t.name); free(t.id); free(t.sspec); free(t.espec); return; }
    if (c->nt == c->cap) { int nc = c->cap ? c->cap * 2 : 16; Task *tt = realloc(c->t, (size_t)nc * sizeof *tt); if (!tt) { dg_fail(c->d, "out of memory"); free(t.name); free(t.id); free(t.sspec); free(t.espec); return; } c->t = tt; c->cap = nc; }
    c->t[c->nt++] = t;
}

static int excluded(const GC *c, double day) {
    long whole = (long)floor(day);
    int dow = (int)(((whole % 7) + 11) % 7), i;   /* 1970-01-01 was a Thursday */
    if (c->ex_dow & (1 << dow)) return 1;
    for (i = 0; i < c->nexd; i++) if ((long)c->exd[i] == whole) return 1;
    return 0;
}

/* the ids of a text (`after a b`, `until a b`): fills *v with the latest end (after) or the earliest start (until); 1 when all are known, 0 when one is not
 * worked out yet, -1 when none of them is a task */
static int refs(GC *c, const char *s, int until, double *v) {
    int any = 0, waiting = 0;
    double best = until ? 1e18 : -1e18;
    while (*s) {
        const char *e;
        int r;
        while (*s == ' ') s++;
        e = s;
        while (*e && *e != ' ') e++;
        if (e == s) break;
        r = find_id(c, s, (size_t)(e - s));
        if (r >= 0) {
            if (until ? !c->t[r].has_start : !c->t[r].has_end) waiting = 1;
            else if (until ? c->t[r].start < best : c->t[r].end > best) best = until ? c->t[r].start : c->t[r].end;
            any = 1;
        }
        s = e;
    }
    if (!any) return -1;
    if (waiting) return 0;
    *v = best;
    return 1;
}

static void resolve(GC *c) {
    int pass, i, left = c->nt;
    for (pass = 0; pass <= c->nt && left > 0; pass++) {
        for (i = 0; i < c->nt; i++) {
            Task *t = &c->t[i];
            double v;
            if (!t->has_start) {
                if (t->sspec && parse_date(c, t->sspec, strlen(t->sspec), &v)) { t->start = v; t->has_start = 1; }
                else if (t->sspec && !strncmp(t->sspec, "after ", 6)) {
                    int r = refs(c, t->sspec + 6, 0, &v);
                    if (r == 1) { t->start = v; t->has_start = 1; }
                    else if (r < 0) { t->start = c->today; t->has_start = 1; }        /* Mermaid starts a task after an unknown id today */
                } else if (t->sspec) { dg_fail(c->d, "unknown start: %.*s", (int)(strlen(t->sspec) > 20 ? 20 : strlen(t->sspec)), t->sspec); return; }
                else if (t->prev < 0) { t->start = c->today; t->has_start = 1; }        /* the first task with no start begins today, as in Mermaid */
                else if (c->t[t->prev].has_end) { t->start = c->t[t->prev].end; t->has_start = 1; }
            }
            if (t->has_start && !t->has_end) {
                const char *e = t->espec;
                if (parse_date(c, e, strlen(e), &v)) { t->end = v + (c->inclusive ? 1.0 : 0.0); t->manual_end = 1; t->has_end = 1; }
                else if (parse_duration(e, strlen(e), &v)) { t->end = t->start + v; t->has_end = 1; }
                else if (!strncmp(e, "until ", 6)) {
                    int r = refs(c, e + 6, 1, &v);
                    if (r == 1) { t->end = v; t->manual_end = 1; t->has_end = 1; }
                    else if (r < 0) { t->end = t->start; t->has_end = 1; }
                } else { dg_fail(c->d, "unknown end or duration: %.*s", (int)(strlen(e) > 20 ? 20 : strlen(e)), e); return; }
                if (t->has_end) {
                    left--;
                    if (t->end < t->start) t->end = t->start;
                    if ((c->ex_dow || c->nexd) && !t->manual_end && !t->milestone && !t->vert) {   /* excluded days do not count: the task goes on past them */
                        double d0 = floor(t->start), end = t->end;
                        int guard = 0;
                        for (; d0 < end && guard < 20000; d0 += 1.0, guard++) if (excluded(c, d0)) end += 1.0;
                        t->end = end;
                    }
                }
            }
        }
    }
    if (left > 0) dg_fail(c->d, "the tasks wait on each other (after and until go round in a circle)");
}

static void format_date(const char *fmt, double day, char *out, size_t cap) {
    long y;
    unsigned m, d;
    static const char *const mon[] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
    static const char *const monl[] = { "January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December" };
    static const char *const wd[] = { "Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat" };
    static const char *const wdl[] = { "Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday" };
    double msd = floor(day * 86400000.0 + 0.5);
    long whole = (long)floor(msd / 86400000.0);
    long ms_in_day = (long)(msd - (double)whole * 86400000.0);
    int secs = (int)(ms_in_day / 1000), hh = secs / 3600, mm = (secs / 60) % 60, ss = secs % 60, dow = (int)(((whole % 7) + 11) % 7);   /* 1970-01-01 was a Thursday */
    size_t o = 0;
    civil_from_days(whole, &y, &m, &d);
    while (*fmt && o + 24 < cap) {
        if (*fmt == '%' && fmt[1]) {
            char tmp[40];
            fmt++;
            if ((*fmt == '-' || *fmt == '_' || *fmt == '0') && fmt[1]) fmt++;   /* d3's padding flags: read and the default kept */
            switch (*fmt) {
            case 'Y': snprintf(tmp, sizeof tmp, "%ld", y); break;
            case 'y': snprintf(tmp, sizeof tmp, "%02ld", ((y % 100) + 100) % 100); break;
            case 'm': snprintf(tmp, sizeof tmp, "%02u", m); break;
            case 'd': snprintf(tmp, sizeof tmp, "%02u", d); break;
            case 'e': snprintf(tmp, sizeof tmp, "%u", d); break;
            case 'b': case 'h': snprintf(tmp, sizeof tmp, "%s", mon[m - 1]); break;
            case 'B': snprintf(tmp, sizeof tmp, "%s", monl[m - 1]); break;
            case 'a': snprintf(tmp, sizeof tmp, "%s", wd[dow]); break;
            case 'A': snprintf(tmp, sizeof tmp, "%s", wdl[dow]); break;
            case 'w': snprintf(tmp, sizeof tmp, "%d", dow); break;
            case 'u': snprintf(tmp, sizeof tmp, "%d", dow ? dow : 7); break;
            case 'H': snprintf(tmp, sizeof tmp, "%02d", hh); break;
            case 'I': snprintf(tmp, sizeof tmp, "%02d", hh % 12 ? hh % 12 : 12); break;
            case 'p': snprintf(tmp, sizeof tmp, "%s", hh < 12 ? "AM" : "PM"); break;
            case 'M': snprintf(tmp, sizeof tmp, "%02d", mm); break;
            case 'S': snprintf(tmp, sizeof tmp, "%02d", ss); break;
            case 'L': snprintf(tmp, sizeof tmp, "%03ld", ms_in_day % 1000); break;
            case 's': snprintf(tmp, sizeof tmp, "%.0f", floor(msd / 1000.0)); break;
            case 'Q': snprintf(tmp, sizeof tmp, "%.0f", msd); break;
            case 'q': snprintf(tmp, sizeof tmp, "%u", (m + 2) / 3); break;
            case 'j': snprintf(tmp, sizeof tmp, "%03ld", whole - days_from_civil(y, 1, 1) + 1); break;
            case 'U': { long jan1 = days_from_civil(y, 1, 1); int jdow = (int)(((jan1 % 7) + 11) % 7); snprintf(tmp, sizeof tmp, "%02ld", (whole - jan1 + jdow) / 7); break; }
            case 'x': snprintf(tmp, sizeof tmp, "%u/%u/%ld", m, d, y); break;
            case 'X': snprintf(tmp, sizeof tmp, "%d:%02d:%02d %s", hh % 12 ? hh % 12 : 12, mm, ss, hh < 12 ? "AM" : "PM"); break;
            case 'Z': snprintf(tmp, sizeof tmp, "+0000"); break;
            case '%': snprintf(tmp, sizeof tmp, "%%"); break;
            default: snprintf(tmp, sizeof tmp, "%%%c", *fmt); break;
            }
            memcpy(out + o, tmp, strlen(tmp)); o += strlen(tmp);
            fmt++;
        } else out[o++] = *fmt++;
    }
    out[o] = 0;
}

static int weekday_of(const char *s, size_t n) {
    static const char *const names[] = { "sunday", "monday", "tuesday", "wednesday", "thursday", "friday", "saturday" };
    int i;
    for (i = 0; i < 7; i++) if (strlen(names[i]) == n && !strncmp(s, names[i], n)) return i;
    return -1;
}

/* the tick spacing in days from `tickInterval 1week` (a number and millisecond, second, minute, hour, day, week or month; 0 when not set) */
static double tick_of(const char *s, int *months) {
    char *e;
    double v = strtod(s, &e);
    *months = 0;
    if (e == s || v <= 0) return 0;
    if (!strcmp(e, "millisecond")) return v / 86400000.0;
    if (!strcmp(e, "second")) return v / 86400.0;
    if (!strcmp(e, "minute")) return v / 1440.0;
    if (!strcmp(e, "hour")) return v / 24.0;
    if (!strcmp(e, "day")) return v;
    if (!strcmp(e, "week")) return v * 7.0;
    if (!strcmp(e, "month")) { *months = (int)v; return v * 30.0; }
    return 0;
}

int dg_gantt(ExDiagram *d, DgLines *L) {
    GC c;
    const char *line;
    size_t ln;
    int i, s, wkend_fri = 0, ex_weekends = 0;
    memset(&c, 0, sizeof c);
    c.d = d;
    c.today = floor((double)time(NULL) / 86400.0);
    while (!d->has_err && dg_next_line(L, &line, &ln)) {
        size_t q = 0;
        while (q < ln && (line[q] == ' ' || line[q] == '\t')) q++;
        line += q; ln -= q;
        while (ln && line[ln - 1] == ';') ln--;
#define KW(w) (ln >= strlen(w) && !strncmp(line, w, strlen(w)) && (ln == strlen(w) || line[strlen(w)] == ' ' || line[strlen(w)] == '\t'))
#define ARG(w, a, al) const char *a = line + strlen(w); size_t al = ln - strlen(w); trim(&a, &al)
        if (KW("title")) { free(c.title); c.title = dg_clean_label(line + 5, ln - 5); }
        else if (KW("dateFormat")) { ARG("dateFormat", a, al); free(c.datefmt); c.datefmt = dg_strndup(a, al); }
        else if (KW("axisFormat")) { ARG("axisFormat", a, al); free(c.axis); c.axis = dg_strndup(a, al); }
        else if (KW("tickInterval")) { ARG("tickInterval", a, al); free(c.tick); c.tick = dg_strndup(a, al); }
        else if (KW("section")) {
            char **t = realloc(c.sec, (size_t)(c.nsec + 1) * sizeof *t);
            if (!t) { dg_fail(d, "out of memory"); break; }
            c.sec = t;
            c.sec[c.nsec++] = dg_clean_label(line + 7, ln - 7);
        }
        else if (KW("excludes")) {   /* weekends, weekday names and dates, separated by commas or spaces */
            ARG("excludes", a, al);
            while (al > 0) {
                size_t w = 0;
                int wd;
                double v;
                while (w < al && a[w] != ',' && a[w] != ' ') w++;
                if (w == 8 && !strncmp(a, "weekends", 8)) ex_weekends = 1;
                else if ((wd = weekday_of(a, w)) >= 0) c.ex_dow |= 1 << wd;
                else if (w && parse_date(&c, a, w, &v)) { double *t = realloc(c.exd, (size_t)(c.nexd + 1) * sizeof *t); if (t) { c.exd = t; c.exd[c.nexd++] = floor(v); } }
                a += w; al -= w;
                while (al > 0 && (*a == ',' || *a == ' ')) { a++; al--; }
            }
        }
        else if (KW("weekend")) { ARG("weekend", a, al); if (al == 6 && !strncmp(a, "friday", 6)) wkend_fri = 1; }
        else if (KW("weekday")) { ARG("weekday", a, al); int wd = weekday_of(a, al); if (wd >= 0) c.week_start = wd; }
        else if (KW("todayMarker")) { ARG("todayMarker", a, al); if (al == 3 && !strncmp(a, "off", 3)) c.today_off = 1; }
        else if (KW("inclusiveEndDates")) c.inclusive = 1;
        else if (KW("displayMode")) { ARG("displayMode", a, al); c.compact = al == 7 && !strncmp(a, "compact", 7); }
        else if (KW("includes") || KW("topAxis") || KW("accTitle") || KW("accDescr") || KW("click") || KW("call") || (ln >= 9 && !strncmp(line, "accTitle:", 9)) || (ln >= 9 && !strncmp(line, "accDescr", 8))) {}
        else {
            if (c.nsec == 0) { char **t = malloc(sizeof *t); if (!t) { dg_fail(d, "out of memory"); break; } c.sec = t; c.sec[0] = dg_strndup("", 0); c.nsec = 1; }
            add_task(&c, line, ln);
        }
#undef ARG
#undef KW
    }
    if (ex_weekends) c.ex_dow |= wkend_fri ? (1 << 5) | (1 << 6) : (1 << 6) | 1;
    if (d->has_err) goto done;
    if (!c.title && d->title) c.title = dg_strndup(d->title, strlen(d->title));   /* the front matter's title */
    if (c.title) d->titled = 1;
    if (c.nt == 0) {   /* an empty chart: its title, or nothing to draw */
        if (c.title) dg_label(d, 0, 0.6f, c.title, strlen(c.title), 1, 1.2f, EXD_C_TEXT, 1);
        dg_finalize(d, 0.8f);
        goto done;
    }
    resolve(&c);
    if (d->has_err) goto done;
    {
        double t0 = 1e18, t1 = -1e18, span, step = 1.0;
        float W = 44.0f, left = 0, top, rowh = 1.9f, scale, y;
        static const double steps[] = { 1.0 / 86400, 5.0 / 86400, 15.0 / 86400, 30.0 / 86400, 1.0 / 1440, 5.0 / 1440, 15.0 / 1440, 30.0 / 1440, 1.0 / 24, 3.0 / 24, 6.0 / 24, 12.0 / 24,
                                         1, 2, 5, 7, 14, 30, 60, 91, 182, 365, 730, 1825, 3650, 36500 };
        size_t k;
        const char *fmt;
        char lab[96];
        float tick_y;
        int months = 0, *rowof = calloc((size_t)(c.nt > 0 ? c.nt : 1), sizeof(int)), nrows = 0;
        if (!rowof) { dg_fail(d, "out of memory"); goto done; }
        for (i = 0; i < c.nt; i++) { if (c.t[i].start < t0) t0 = c.t[i].start; if (c.t[i].end > t1) t1 = c.t[i].end; }
        span = t1 - t0;
        if (span <= 0) span = 1.0 / 1440.0;
        scale = W / (float)span;
        if (c.tick) step = tick_of(c.tick, &months);
        fmt = c.axis && *c.axis ? c.axis : (span < 2.0 && floor(t0) == floor(t1 - 1e-9) ? "%H:%M" : "%Y-%m-%d");
        if (!c.tick || step <= 0 || span / step > 60) {   /* as many ticks as their labels have room for, at most 11 */
            float lw;
            double most;
            format_date(fmt, t0, lab, sizeof lab);
            dg_text_size(d, lab, strlen(lab), 0.85f, &lw, NULL);
            most = floor((double)W / ((double)lw + 1.2));
            if (most > 11) most = 11;
            if (most < 2) most = 2;
            months = 0;
            for (k = 0; k < sizeof steps / sizeof steps[0]; k++) { step = steps[k]; if (span / step <= most) break; }
        }
        for (s = 0; s < c.nsec; s++) { float tw; if (!*c.sec[s]) continue; dg_text_size(d, c.sec[s], strlen(c.sec[s]), 1.0f, &tw, NULL); if (tw + 1.5f > left) left = tw + 1.5f; }
        top = c.title ? 3.2f : 0.5f;
        tick_y = top + 0.6f;
        if (c.title) dg_label(d, left + W / 2.0f, 0.9f, c.title, strlen(c.title), 0, 1.2f, EXD_C_TEXT, 1);
        y = top + 1.8f;
        {   /* the rows: one a task, or in compact mode a task goes up into the first row of its section where it does not overlap */
            int row = 0;
            for (s = 0; s < c.nsec; s++) {
                int first_row = row, used = 0;
                for (i = 0; i < c.nt; i++) {
                    int r2, j;
                    if (c.t[i].section != s || c.t[i].vert) continue;
                    r2 = first_row;
                    if (c.compact)
                        for (;; r2++) {
                            int clash = 0;
                            for (j = 0; j < i; j++) if (c.t[j].section == s && !c.t[j].vert && rowof[j] == r2 && c.t[j].start < c.t[i].end && c.t[i].start < c.t[j].end) { clash = 1; break; }
                            if (!clash) break;
                        }
                    else r2 = first_row + used;
                    rowof[i] = r2;
                    if (r2 - first_row + 1 > used) used = r2 - first_row + 1;
                }
                row += used;
            }
            nrows = row;
        }
        {   /* section bands, excluded days, ticks, bars */
            float total_h = (float)nrows * rowh;
            int row = 0;
            for (s = 0; s < c.nsec; s++) {
                int rows = 0, lo = 1 << 30, hi = -1;
                for (i = 0; i < c.nt; i++) if (c.t[i].section == s && !c.t[i].vert) { if (rowof[i] < lo) lo = rowof[i]; if (rowof[i] > hi) hi = rowof[i]; }
                if (hi < 0) continue;
                rows = hi - lo + 1;
                if ((s % 2) == 0) dg_box(d, EXD_RECT, 0, y + (float)row * rowh, left + W + 1.0f, (float)rows * rowh, EXD_C_PANEL, 0);
                if (*c.sec[s]) dg_label(d, 0.6f, y + ((float)row + (float)rows / 2.0f) * rowh, c.sec[s], strlen(c.sec[s]), 1, 1.0f, EXD_C_TEXT, 1);
                row += rows;
            }
            if ((c.ex_dow || c.nexd) && span <= 400) {   /* excluded days: a faint band across the rows */
                double day;
                for (day = floor(t0); day < t1; day += 1.0) {
                    float x0, x1;
                    if (!excluded(&c, day)) continue;
                    x0 = left + (float)((day < t0 ? t0 : day) - t0) * scale; x1 = left + (float)((day + 1 > t1 ? t1 : day + 1) - t0) * scale;
                    if (x1 > x0) dg_box(d, EXD_RECT, x0, y, x1 - x0, total_h, EXD_C_NODE_FILL, 0);
                }
            }
            {   /* ticks and their grid lines */
                double day;
                int guard = 0;
                if (months > 0) {   /* calendar months */
                    long yy; unsigned mo, dd;
                    civil_from_days((long)floor(t0), &yy, &mo, &dd);
                    day = (double)days_from_civil(yy, mo, 1);
                } else if (step >= 7.0 && fmod(step, 7.0) == 0) {   /* weeks start on `weekday` */
                    long w0 = (long)floor(t0);
                    int dow = (int)(((w0 % 7) + 11) % 7);
                    day = (double)(w0 - ((dow - c.week_start + 7) % 7));
                } else day = floor(t0 / step) * step;
                while (day <= t1 + 1e-9 && guard < 80) {
                    float x;
                    if (day >= t0 - 1e-9) {
                        float ln2[4];
                        x = left + (float)(day - t0) * scale;
                        ln2[0] = x; ln2[1] = tick_y + 0.6f; ln2[2] = x; ln2[3] = y + total_h;
                        dg_line(d, ln2, 2, EXD_C_NODE_STROKE, 2, 0, 0);
                        format_date(fmt, day, lab, sizeof lab);
                        dg_label(d, x, tick_y, lab, strlen(lab), 0, 0.85f, EXD_C_MUTED, 0);
                    }
                    guard++;
                    if (months > 0) { long yy; unsigned mo, dd; civil_from_days((long)floor(day), &yy, &mo, &dd); mo += (unsigned)months; while (mo > 12) { mo -= 12; yy++; } day = (double)days_from_civil(yy, mo, 1); }
                    else day += step;
                }
            }
            for (i = 0; i < c.nt; i++) {
                float x0, x1, by, bw, tw;
                const Task *t = &c.t[i];
                if (t->vert) continue;
                x0 = left + (float)(t->start - t0) * scale; x1 = left + (float)(t->end - t0) * scale;
                by = y + (float)rowof[i] * rowh + 0.35f;
                bw = x1 - x0;
                dg_text_size(d, t->name, strlen(t->name), 0.95f, &tw, NULL);
                if (t->milestone) {
                    float mx = x0 + bw / 2.0f;
                    dg_box(d, EXD_DIAMOND, mx - 0.6f, by - 0.0f, 1.2f, 1.2f, t->crit ? EXD_C_ERROR : EXD_C_ACCENT, t->crit ? EXD_C_ERROR : EXD_C_NODE_STROKE);
                    dg_label(d, mx + 1.0f, by + 0.6f, t->name, strlen(t->name), 1, 0.95f, EXD_C_TEXT, 0);
                } else {
                    int fill = t->done ? EXD_C_NODE_FILL : (t->active ? EXD_C_ACCENT : EXD_C_ACCENT_FILL);
                    if (t->crit && !t->done) fill = t->active ? EXD_C_ERROR : EXD_C_NODE_FILL;
                    if (bw < 0.2f) bw = 0.2f;
                    dg_box(d, EXD_ROUND, x0, by, bw, 1.2f, fill, t->crit ? EXD_C_ERROR : EXD_C_NODE_STROKE);
                    if (tw + 0.8f <= bw) { int solid = fill == EXD_C_ACCENT || fill == EXD_C_ERROR; ExDItem *lt = dg_label(d, x0 + bw / 2.0f, by + 0.6f, t->name, strlen(t->name), 0, 0.95f, solid ? EXD_C_BEST : EXD_C_TEXT, 0); if (lt && solid) lt->fill = (uint8_t)fill; }
                    else dg_label(d, x0 + bw + 0.5f, by + 0.6f, t->name, strlen(t->name), 1, 0.95f, EXD_C_TEXT, 0);
                }
            }
            for (i = 0; i < c.nt; i++) {   /* vertical markers (`vert`), over the bars */
                const Task *t = &c.t[i];
                float x, ln2[4];
                if (!t->vert) continue;
                x = left + (float)(t->start - t0) * scale;
                ln2[0] = x; ln2[1] = tick_y + 0.6f; ln2[2] = x; ln2[3] = y + total_h;
                dg_line(d, ln2, 2, EXD_C_ACCENT, 0, 0, 0);
                dg_label(d, x, y + total_h + 0.8f, t->name, strlen(t->name), 0, 0.85f, EXD_C_ACCENT, 0);
            }
            if (!c.today_off && c.today >= t0 && c.today <= t1) {   /* today */
                float x = left + (float)(c.today - t0) * scale, ln2[4];
                ln2[0] = x; ln2[1] = tick_y + 0.6f; ln2[2] = x; ln2[3] = y + total_h;
                {
                    ExDItem *it = dg_line(d, ln2, 2, EXD_C_ERROR, 0, 0, 0);
                    if (it) it->width = 0.12f;
                }
            }
        }
        free(rowof);
    }
    dg_finalize(d, 0.8f);
done:
    for (i = 0; i < c.nt; i++) { free(c.t[i].name); free(c.t[i].id); free(c.t[i].sspec); free(c.t[i].espec); }
    for (s = 0; s < c.nsec; s++) free(c.sec[s]);
    free(c.t); free(c.sec); free(c.title); free(c.axis); free(c.datefmt); free(c.tick); free(c.exd);
    return d->has_err ? -1 : 0;
}
