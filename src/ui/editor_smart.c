/* Typing helpers (docs/formats.md, "Typing helpers: smart lists and auto-pairing"): what Enter does in a list or a quote, and the
 * pairing of brackets and Markdown marks. They work on a document and one selection, so tests drive them without a window; the editor
 * decides when they apply (not in plain fields, not with several cursors, only for a key that types one character) and tells them whether
 * the caret is in text where Markdown has no meaning (`in_literal`). Every function returns 1 if it changed the text or the caret and 0
 * if the key should type as usual. Each change is one undo step of its own. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "exhaust_editor.h"
#include "exhaust_markdown.h"

#define LINE_CAP 8192

static int is_blank(char c) { return c == ' ' || c == '\t'; }
static int is_digit(char c) { return c >= '0' && c <= '9'; }
/* A byte of a word: ASCII letters and digits, and every byte of a multi-byte character. */
static int is_word(unsigned char c) { return is_digit((char)c) || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c >= 0x80; }

static size_t lo_of(ExSel s) { return s.anchor < s.head ? s.anchor : s.head; }
static size_t hi_of(ExSel s) { return s.anchor < s.head ? s.head : s.anchor; }

/* ---- Enter ---- */

typedef struct Prefix {
    size_t quote_end;      /* after the quote marks and the one blank that follows the last of them; 0 if the line is not in a quote */
    size_t indent;         /* blanks between quote_end and the marker */
    size_t mstart, mend;   /* the list marker, mend after its last character */
    size_t box;            /* where the task box starts, when task is set */
    size_t content;        /* where the text of the item (or of the quoted line) starts */
    size_t min_col;        /* the first column an Enter with a caret counts from: content, or just past the marker when nothing follows it */
    int list, task, number;
    unsigned long n;       /* the number of a numbered item */
    char delim;            /* '.' or ')' for a numbered item */
} Prefix;

static void prefix_parse(const char *ln, size_t n, Prefix *p) {
    size_t i = 0, j;
    memset(p, 0, sizeof *p);
    while (i < n && is_blank(ln[i])) i++;
    if (i < n && ln[i] == '>') {
        while (i < n && ln[i] == '>') {
            i++;
            if (i < n && ln[i] == ' ') i++;
            else break;                                    /* ">text": no blank, and no second mark after it */
        }
        p->quote_end = i;
    } else i = 0;
    j = i;
    while (j < n && is_blank(ln[j])) j++;
    p->indent = j - p->quote_end;
    p->mstart = j;
    if (j + 1 < n && (ln[j] == '-' || ln[j] == '*' || ln[j] == '+') && is_blank(ln[j + 1])) {
        p->list = 1; p->mend = j + 1;
    } else {
        size_t k = j;
        unsigned long v = 0;
        while (k < n && is_digit(ln[k]) && k - j < 9) { v = v * 10 + (unsigned long)(ln[k] - '0'); k++; }
        if (k > j && k + 1 < n && (ln[k] == '.' || ln[k] == ')') && is_blank(ln[k + 1])) {
            p->list = 1; p->number = 1; p->n = v; p->delim = ln[k]; p->mend = k + 1;
        }
    }
    if (!p->list) { p->content = p->min_col = p->quote_end; return; }
    j = p->mend;
    while (j < n && is_blank(ln[j])) j++;
    if (j + 3 <= n && ln[j] == '[' && (ln[j + 1] == ' ' || ln[j + 1] == 'x' || ln[j + 1] == 'X') && ln[j + 2] == ']' && (j + 3 == n || is_blank(ln[j + 3]))) {
        p->task = 1; p->box = j;
        j += 3;
        while (j < n && is_blank(ln[j])) j++;
    }
    p->content = j;
    p->min_col = j;
    if (j >= n) { size_t m = (p->task ? p->box + 3 : p->mend) + 1; p->min_col = m < n ? m : n; }
}

/* Where the text of a line starts after its quote marks, list marker and task box (0 for any other line): the wrapped rows of a quote or a list item hang under it. */
size_t ex_line_hang_prefix(const char *ln, size_t n) {
    Prefix p;
    prefix_parse(ln, n, &p);
    if (!p.list && !p.quote_end) return 0;
    return p.content < n ? p.content : 0;
}

/* ---- numbered lists (W4): which items are siblings, and keeping their numbers consecutive ---- */

/* What a line is, for deciding whether it belongs to a list. */
typedef struct Item {
    int kind;                    /* 0 not a list item, 1 a bullet, 2 a numbered item */
    int blank;                   /* nothing but blanks */
    char quote[64]; size_t qn;   /* the text before the blanks of the marker: the quote marks, as written */
    size_t indent;               /* the blanks before the marker (or, for text, before the text), in columns: a tab is four */
    char delim;                  /* '.' or ')' */
    unsigned long n;
    size_t digit_off, digit_len; /* where the number's digits are, in the document */
} Item;

static size_t cols_of(const char *p, size_t n) { size_t i, c = 0; for (i = 0; i < n; i++) c += p[i] == '\t' ? 4 : 1; return c; }

static int read_item(const ExBuffer *b, size_t line, Item *it) {
    char ln[300], last;
    size_t ls, le, n, i;
    Prefix p;
    memset(it, 0, sizeof *it);
    if (line >= ex_buffer_line_count(b)) return 0;
    ls = ex_buffer_line_start(b, line);
    le = line + 1 < ex_buffer_line_count(b) ? ex_buffer_line_start(b, line + 1) - 1 : ex_buffer_size(b);
    if (le > ls && ex_buffer_read(b, le - 1, &last, 1) == 1 && last == '\r') le--;
    n = le - ls;
    if (n > sizeof ln - 1) n = sizeof ln - 1;
    n = ex_buffer_read(b, ls, ln, n);
    for (i = 0; i < n && is_blank(ln[i]); i++) {}
    if (i == n) { it->blank = 1; return 1; }
    prefix_parse(ln, n, &p);
    it->qn = p.quote_end < sizeof it->quote ? p.quote_end : sizeof it->quote;
    memcpy(it->quote, ln, it->qn);
    it->indent = cols_of(ln + p.quote_end, p.indent);
    if (p.list) {
        it->kind = p.number ? 2 : 1;
        it->delim = p.number ? p.delim : ln[p.mstart];
        it->n = p.n;
        it->digit_off = ls + p.mstart; it->digit_len = p.mend - 1 - p.mstart;
    }
    return 1;
}

static int same_quote(const Item *a, const Item *b) { return a->qn == b->qn && memcmp(a->quote, b->quote, a->qn) == 0; }

/* The item above `line` that is a sibling of `like` (same quote marks, same indent, numbered, same delimiter), skipping lines indented
 * deeper; 0 when the list starts there (a shallower line, text or another kind of item comes first). */
static int prev_sibling(const ExBuffer *b, size_t line, const Item *like, Item *out) {
    size_t l;
    for (l = line; l > 0 && line - l < 20000; l--) {
        Item it;
        read_item(b, l - 1, &it);
        if (it.blank) continue;
        if (!same_quote(&it, like)) return 0;
        if (it.kind) {
            if (it.indent > like->indent) continue;
            if (it.indent == like->indent && it.kind == 2 && it.delim == like->delim) { *out = it; return 1; }
            return 0;
        }
        if (it.indent > like->indent) continue;                       /* text under a deeper item, or under this level's item */
        return 0;
    }
    return 0;
}

typedef struct Fix { ExChange c[128]; char num[128][12]; size_t n; } Fix;

static void fix_add(Fix *f, size_t off, size_t len, unsigned long v) {
    if (f->n >= 128) return;
    f->c[f->n].offset = off; f->c[f->n].remove_len = len;
    f->c[f->n].text_len = (size_t)snprintf(f->num[f->n], sizeof f->num[0], "%lu", v);
    f->c[f->n].text = f->num[f->n];
    f->n++;
}

/* The siblings of `like` from line `first` on: while a sibling's number is the one that came next in the old sequence (old_next, then one more
 * each time), it becomes the one after pred (pred + 1, +2 ...). Stops at the first that is not in step, and where the list ends. */
static void renumber_from(const ExBuffer *b, size_t first, const Item *like, unsigned long pred, unsigned long old_next, Fix *f) {
    size_t l, lines = ex_buffer_line_count(b);
    for (l = first; l < lines && l - first < 20000; l++) {
        Item it;
        read_item(b, l, &it);
        if (it.blank) continue;
        if (!same_quote(&it, like)) break;
        if (it.kind) {
            if (it.indent > like->indent) continue;                   /* a child */
            if (it.indent < like->indent || it.kind != 2 || it.delim != like->delim) break;
            if (it.n != old_next) break;
            pred++;
            if (pred > 999999999ul) break;
            if (pred != it.n) fix_add(f, it.digit_off, it.digit_len, pred);
            old_next = it.n + 1;
            continue;
        }
        if (it.indent > like->indent) continue;                       /* text that belongs to an item */
        break;
    }
}

static int fix_apply(ExDoc *d, Fix *f) { return f->n == 0 ? 0 : ex_doc_amend(d, f->c, f->n) == 0; }

/* A numbered item the user's edit took out of (or put into) a list is described by this, so the numbers after it can follow. */
int ex_doc_list_probe(const ExDoc *d, size_t line, ExListMark *m) {
    Item it;
    memset(m, 0, sizeof *m);
    if (!read_item(ex_doc_buffer(d), line, &it) || it.kind != 2) return 0;
    memcpy(m->quote, it.quote, it.qn); m->qn = it.qn; m->indent = it.indent; m->delim = it.delim; m->n = it.n; m->numbered = 1;
    return 1;
}

static void mark_item(const ExListMark *m, Item *it) {
    memset(it, 0, sizeof *it);
    memcpy(it->quote, m->quote, m->qn); it->qn = m->qn; it->indent = m->indent; it->delim = m->delim; it->kind = 2; it->n = m->n;
}

/* An item described by `m` is gone from `line` (the line after it, now): the siblings after it count on. */
int ex_doc_list_removed(ExDoc *d, size_t line, const ExListMark *m) {
    Item like, y;
    Fix f;
    unsigned long pred;
    if (!m->numbered || m->n == 0) return 0;
    mark_item(m, &like);
    f.n = 0;
    pred = prev_sibling(ex_doc_buffer(d), line, &like, &y) ? y.n : m->n - 1;
    renumber_from(ex_doc_buffer(d), line, &like, pred, m->n + 1, &f);
    return fix_apply(d, &f);
}

/* Enter started the numbered item on `line`: the siblings after it move down one. */
static int list_inserted(ExDoc *d, size_t line) {
    Item it;
    Fix f;
    if (!read_item(ex_doc_buffer(d), line, &it) || it.kind != 2) return 0;
    f.n = 0;
    renumber_from(ex_doc_buffer(d), line + 1, &it, it.n, it.n, &f);
    return fix_apply(d, &f);
}

int ex_doc_smart_tab(ExDoc *d, int outdent, const ExFormatOptions *fmt) {
    ExListMark m;
    ExSel s;
    size_t line, i;
    int have = 0, rc;
    const ExBuffer *b = ex_doc_buffer(d);
    if (ex_doc_sel_count(d) == 1) {
        s = ex_doc_sel(d, 0);
        line = ex_buffer_line_of_offset(b, lo_of(s));
        if (ex_buffer_line_of_offset(b, hi_of(s)) == line) have = ex_doc_list_probe(d, line, &m);
    }
    rc = ex_doc_format(d, outdent ? EX_FMT_UNINDENT : EX_FMT_INDENT, fmt);
    if (!rc || !have) return rc;
    {
        Item x, like, y;
        Fix f;
        f.n = 0;
        if (!read_item(ex_doc_buffer(d), line, &x) || x.kind != 2 || x.indent == m.indent) return rc;
        mark_item(&m, &like);
        if (!outdent && x.indent > m.indent) {
            /* moved in: the siblings it left count on; it takes the next number of the items beside it at its new level, or 1 */
            unsigned long k = 1;
            Item at_new = x;
            if (prev_sibling(ex_doc_buffer(d), line, &at_new, &y)) k = y.n + 1;
            if (k != x.n) fix_add(&f, x.digit_off, x.digit_len, k);
            if (m.n > 0) {
                unsigned long pred = prev_sibling(ex_doc_buffer(d), line, &like, &y) ? y.n : m.n - 1;
                renumber_from(ex_doc_buffer(d), line + 1, &like, pred, m.n + 1, &f);
            }
        } else if (outdent && x.indent < m.indent) {
            /* moved out: it takes the next number of the items at its new level, and the ones after it there move down one */
            if (prev_sibling(ex_doc_buffer(d), line, &x, &y)) {
                unsigned long k = y.n + 1;
                if (k != x.n) fix_add(&f, x.digit_off, x.digit_len, k);
                renumber_from(ex_doc_buffer(d), line + 1, &x, k, y.n + 1, &f);
            }
        }
        for (i = 1; i < f.n; i++) if (f.c[i].offset < f.c[i - 1].offset) return rc;     /* not in order: leave it */
        fix_apply(d, &f);
    }
    return rc;
}

/* What Enter does for one selection. */
typedef struct Plan {
    int listy;           /* the line is in a list or a quote (else Enter is a plain line break) */
    ExChange c;
    char text[LINE_CAP + 64];
    ExSel after;
    int numbered_exit;   /* a top-level numbered item was emptied: the numbers after it follow */
    ExListMark mark;     /* that item */
    size_t exit_line;
} Plan;

static void enter_plan(const ExBuffer *b, ExSel s, Plan *pl) {
    size_t lo = lo_of(s), hi = hi_of(s), line, ls, le, n, i, w;
    char ln[LINE_CAP], last;
    int truncated = 0, empty;
    Prefix p;
    ExChange *c = &pl->c;
    char *nw = pl->text;
    pl->listy = 0; pl->numbered_exit = 0;
    line = ex_buffer_line_of_offset(b, lo);
    ls = ex_buffer_line_start(b, line);
    le = line + 1 < ex_buffer_line_count(b) ? ex_buffer_line_start(b, line + 1) - 1 : ex_buffer_size(b);
    if (le > ls && ex_buffer_read(b, le - 1, &last, 1) == 1 && last == '\r') le--;
    n = le - ls;
    if (n > LINE_CAP - 1) { n = LINE_CAP - 1; truncated = 1; }
    n = ex_buffer_read(b, ls, ln, n);
    ln[n] = 0;
    prefix_parse(ln, n, &p);
    if (!p.list && !p.quote_end) return;
    if (lo - ls < p.min_col) return;                                /* the caret is inside the marker: a plain line break */
    pl->listy = 1;
    i = p.content;
    while (i < n && is_blank(ln[i])) i++;
    empty = !truncated && i >= n;
    if (empty && lo == hi) {
        /* nothing after the prefix: leave the list or the quote */
        if (p.list && p.indent > 0) {
            size_t k = 0, end = p.quote_end + p.indent;
            if (ln[end - 1] == '\t') k = 1;
            else while (k < 4 && k < p.indent && ln[end - 1 - k] == ' ') k++;
            c->offset = ls + end - k; c->remove_len = k;
            pl->after.anchor = pl->after.head = lo - k;
        } else if (p.list) {
            c->offset = ls + p.quote_end; c->remove_len = le - (ls + p.quote_end);
            pl->after.anchor = pl->after.head = ls + p.quote_end;
            if (p.number) {                                         /* the item leaves its list: the numbers after it follow (W4) */
                Item it;
                memset(&it, 0, sizeof it);
                it.kind = 2; it.qn = p.quote_end < sizeof it.quote ? p.quote_end : sizeof it.quote; memcpy(it.quote, ln, it.qn);
                it.indent = 0; it.delim = p.delim; it.n = p.n;
                memcpy(pl->mark.quote, it.quote, it.qn); pl->mark.qn = it.qn; pl->mark.indent = 0; pl->mark.delim = p.delim; pl->mark.n = p.n; pl->mark.numbered = 1;
                pl->numbered_exit = 1; pl->exit_line = line;
            }
        } else {
            c->offset = ls; c->remove_len = le - ls;
            pl->after.anchor = pl->after.head = ls;
        }
        c->text = ""; c->text_len = 0;
        return;
    }
    /* the next line starts with the same prefix */
    w = 0;
    nw[w++] = '\n';
    if (!p.list) {
        memcpy(nw + w, ln, p.quote_end); w += p.quote_end;
    } else {
        memcpy(nw + w, ln, p.mstart); w += p.mstart;                       /* the blanks and quote marks before the marker */
        if (p.number) w += (size_t)snprintf(nw + w, 32, "%lu%c", p.n + 1, p.delim);
        else nw[w++] = ln[p.mstart];
        for (i = p.mend; i < (p.task ? p.box : p.content); i++) nw[w++] = ln[i];   /* the blanks after the marker, as they were */
        if (p.task) {
            nw[w++] = '['; nw[w++] = ' '; nw[w++] = ']';
            for (i = p.box + 3; i < p.content; i++) nw[w++] = ln[i];
        }
    }
    c->offset = lo; c->remove_len = hi - lo; c->text = nw; c->text_len = w;
    pl->after.anchor = pl->after.head = lo + w;
}

int ex_doc_smart_enter(ExDoc *d, int in_literal) {
    const ExBuffer *b = ex_doc_buffer(d);
    size_t n = ex_doc_sel_count(d), i, listy = 0;
    Plan *pl;
    ExChange *ch;
    ExSel *af;
    int ok;
    if (in_literal || n == 0) return 0;
    if (n == 1) {                                                   /* the common case: one cursor, no allocation of a plan table */
        Plan one, *p = &one;
        enter_plan(b, ex_doc_sel(d, 0), p);
        if (!p->listy) return 0;
        ok = ex_doc_apply(d, &p->c, 1, 0, &p->after, 1) == 0;
        if (ok && p->numbered_exit) ex_doc_list_removed(d, p->exit_line + 1, &p->mark);
        else if (ok && p->c.text_len > 0 && p->c.text[0] == '\n') list_inserted(d, ex_buffer_line_of_offset(ex_doc_buffer(d), p->after.head));
        return ok;
    }
    pl = malloc(n * sizeof *pl);
    ch = malloc(n * sizeof *ch);
    af = malloc(n * sizeof *af);
    if (!pl || !ch || !af) { free(pl); free(ch); free(af); return 0; }
    for (i = 0; i < n; i++) {
        enter_plan(b, ex_doc_sel(d, i), &pl[i]);
        listy += (size_t)pl[i].listy;
    }
    if (!listy) { free(pl); free(ch); free(af); return 0; }
    for (i = 0; i < n; i++) {
        ExSel s = ex_doc_sel(d, i);
        size_t delta = 0, k;
        if (!pl[i].listy) {                                         /* a cursor that is not in a list: a plain line break, the selection replaced */
            pl[i].c.offset = lo_of(s); pl[i].c.remove_len = hi_of(s) - lo_of(s); pl[i].text[0] = '\n'; pl[i].c.text = pl[i].text; pl[i].c.text_len = 1;
            pl[i].after.anchor = pl[i].after.head = lo_of(s) + 1;
        } else if (pl[i].c.text == NULL || pl[i].c.text_len == 0) pl[i].c.text = "";
        else pl[i].c.text = pl[i].text;
        ch[i] = pl[i].c;
        for (k = 0; k < i; k++) delta += pl[k].c.text_len - pl[k].c.remove_len;      /* size_t wraps correctly for a shrinking edit */
        af[i].anchor = af[i].head = pl[i].after.head + delta;
    }
    ok = ex_doc_apply(d, ch, n, 0, af, n) == 0;
    free(pl); free(ch); free(af);
    return ok;
}

/* ---- typing a bracket, a quote or a Markdown mark ---- */

static char closer_of(char c) {
    switch (c) { case '(': return ')'; case '[': return ']'; case '{': return '}'; default: return c; }
}
static int next_ok(int next) { return next == 0 || next == '\n' || next == '\r' || is_blank((char)next) || next == ')' || next == ']' || next == '}'; }

static int wrap(ExDoc *d, ExSel s, char open, char close) {
    size_t lo = lo_of(s), hi = hi_of(s);
    ExChange ch[2];
    ExSel after;
    ch[0].offset = lo; ch[0].remove_len = 0; ch[0].text = &open; ch[0].text_len = 1;
    ch[1].offset = hi; ch[1].remove_len = 0; ch[1].text = &close; ch[1].text_len = 1;
    if (s.anchor <= s.head) { after.anchor = lo + 1; after.head = hi + 1; }
    else { after.anchor = hi + 1; after.head = lo + 1; }
    return ex_doc_apply(d, ch, 2, 0, &after, 1) == 0;
}

/* A Markdown mark goes around the text of the selection, not its blanks: `** beta**` is not bold, so blanks at either end (a double click or a drag
 * that took the space after a word) stay outside the marks, and only the text stays selected. A selection of blanks only is wrapped as it is. */
static int wrap_mark(ExDoc *d, ExSel s, char mark) {
    const ExBuffer *b = ex_doc_buffer(d);
    size_t lo = lo_of(s), hi = hi_of(s);
    char ch;
    while (lo < hi && ex_buffer_read(b, lo, &ch, 1) == 1 && is_blank(ch)) lo++;
    while (hi > lo && ex_buffer_read(b, hi - 1, &ch, 1) == 1 && is_blank(ch)) hi--;
    if (lo == hi) return wrap(d, s, mark, mark);
    if (s.anchor <= s.head) { s.anchor = lo; s.head = hi; } else { s.anchor = hi; s.head = lo; }
    return wrap(d, s, mark, mark);
}

static int insert_pair(ExDoc *d, size_t at, char open, char close) {
    char t[2];
    ExChange c;
    ExSel after;
    t[0] = open; t[1] = close;
    c.offset = at; c.remove_len = 0; c.text = t; c.text_len = 2;
    after.anchor = after.head = at + 1;
    return ex_doc_apply(d, &c, 1, 0, &after, 1) == 0;
}

/* Is the caret inside an apostrophe pair on its line: an odd number of apostrophes before it that are quote marks and not apostrophes
 * between two letters (the one in "don't")? */
static int quote_open(const ExBuffer *b, size_t at) {
    char ln[LINE_CAP];
    size_t line = ex_buffer_line_of_offset(b, at), ls = ex_buffer_line_start(b, line), n = at - ls, i, count = 0;
    if (n > LINE_CAP) { ls = at - LINE_CAP; n = LINE_CAP; }
    n = ex_buffer_read(b, ls, ln, n);
    for (i = 0; i < n; i++) {
        if (ln[i] != '\'') continue;
        if (i > 0 && i + 1 < n && is_word((unsigned char)ln[i - 1]) && is_word((unsigned char)ln[i + 1])) continue;       /* don't */
        count++;
    }
    return count % 2 == 1;
}

int ex_doc_smart_type(ExDoc *d, const char *text, size_t len, const ExSmartOptions *o, int in_literal) {
    const ExBuffer *b = ex_doc_buffer(d);
    ExSel s;
    size_t lo, hi;
    char c, prev = 0, nx = 0;
    int have_prev, have_next, sel, bracket, md;
    if (len != 1 || !o || (!o->brackets && !o->markdown) || ex_doc_sel_count(d) != 1) return 0;
    c = text[0];
    bracket = c == '(' || c == '[' || c == '{' || c == '"' || c == '\'' || c == ')' || c == ']' || c == '}';
    md = c == '*' || c == '_' || c == '~' || c == '=' || c == '$' || c == '`';
    if (!bracket && !md) return 0;
    s = ex_doc_sel(d, 0);
    lo = lo_of(s); hi = hi_of(s);
    sel = lo != hi;
    have_prev = lo > 0 && ex_buffer_read(b, lo - 1, &prev, 1) == 1;
    have_next = hi < ex_buffer_size(b) && ex_buffer_read(b, hi, &nx, 1) == 1;
    if (bracket) {
        if (!o->brackets) return 0;
        if (c == ')' || c == ']' || c == '}' || c == '"') {
            if (!sel && have_next && nx == c) { ex_doc_set_caret(d, lo + 1); ex_doc_seal(d); return 1; }     /* type over the closing character */
        }
        if (c == '\'' && !sel && have_next && nx == c && quote_open(b, lo)) { ex_doc_set_caret(d, lo + 1); ex_doc_seal(d); return 1; }   /* the closing apostrophe of a pair */
        if (c == '(' || c == '[' || c == '{' || c == '"' || c == '\'') {
            if (sel) return wrap(d, s, c, closer_of(c));
            if (!next_ok(have_next ? (unsigned char)nx : 0)) return 0;
            if ((c == '"' || c == '\'') && have_prev && (is_word((unsigned char)prev) || prev == '"' || prev == '\'' || prev == '\\')) return 0;
            if (c == '\'' && have_prev && (prev == ')' || prev == ']' || prev == '}')) return 0;          /* (a)'s */
            return insert_pair(d, lo, c, closer_of(c));
        }
        return 0;
    }
    if (o->markdown && !in_literal) {
        if (sel) return wrap_mark(d, s, c);
        if (c == '`') {
            if (have_next && nx == '`') { ex_doc_set_caret(d, lo + 1); ex_doc_seal(d); return 1; }
            if (have_prev && (prev == '`' || is_word((unsigned char)prev))) return 0;
            if (!next_ok(have_next ? (unsigned char)nx : 0)) return 0;
            return insert_pair(d, lo, c, c);
        }
    }
    return 0;
}

int ex_doc_smart_backspace(ExDoc *d, const ExSmartOptions *o, int in_literal) {
    const ExBuffer *b = ex_doc_buffer(d);
    ExSel s, after;
    size_t at;
    char pv, nx;
    ExChange c;
    int ok = 0;
    if (!o || (!o->brackets && !o->markdown) || ex_doc_sel_count(d) != 1) return 0;
    s = ex_doc_sel(d, 0);
    if (s.anchor != s.head || s.head == 0) return 0;
    at = s.head;
    if (ex_buffer_read(b, at - 1, &pv, 1) != 1 || ex_buffer_read(b, at, &nx, 1) != 1) return 0;
    if (o->brackets && ((pv == '(' && nx == ')') || (pv == '[' && nx == ']') || (pv == '{' && nx == '}') || (pv == '"' && nx == '"') || (pv == '\'' && nx == '\''))) ok = 1;
    if (o->markdown && !in_literal && pv == '`' && nx == '`') ok = 1;
    if (!ok) return 0;
    c.offset = at - 1; c.remove_len = 2; c.text = ""; c.text_len = 0;
    after.anchor = after.head = at - 1;
    return ex_doc_apply(d, &c, 1, 0, &after, 1) == 0;
}

/* ---- task boxes (a click on a checkbox, GitHub issue 7) ---- */

/* Flips the box `[ ]` or `[x]` whose first byte is at `box` (the byte is `[`, the state byte is the next one, then `]`): an open box becomes `[x]`, a done box (x or X)
 * becomes `[ ]`, any other mark (`[?]`) becomes `[x]`. Only that one byte changes, as one undo step, and the selections stay where they were. Returns 1 if it changed. */
int ex_doc_toggle_task_at(ExDoc *d, size_t box) {
    const ExBuffer *b = ex_doc_buffer(d);
    char t[3], mark;
    ExChange c;
    ExSel *sel;
    size_t n = ex_doc_sel_count(d), i;
    int ok;
    if (ex_buffer_read(b, box, t, 3) != 3 || t[0] != '[' || t[2] != ']') return 0;
    mark = t[1] == 'x' || t[1] == 'X' ? ' ' : 'x';
    sel = malloc((n ? n : 1) * sizeof *sel);
    if (!sel) return 0;
    for (i = 0; i < n; i++) sel[i] = ex_doc_sel(d, i);
    c.offset = box + 1; c.remove_len = 1; c.text = &mark; c.text_len = 1;
    ok = ex_doc_apply(d, &c, 1, 0, sel, n) == 0;
    free(sel);
    return ok;
}

typedef struct TaskFind { size_t want, seen, box; int found; } TaskFind;
static int task_find_cb(const ExMdSpan *sp, void *user) {
    TaskFind *f = user;
    if (sp->kind != EX_MD_TASK) return 0;
    if (f->seen++ == f->want) { f->box = sp->start; f->found = 1; return 1; }
    return 0;
}

/* Flips the `index`-th task box of the text (counted from 0 in the order of the text, as reading mode counts its boxes). `expect` is the state the caller drew: 1 an open box,
 * 2 a done one, 0 not checked; a box whose text says otherwise is left alone (the note changed since the page was drawn). Returns 1 if a box was flipped. */
int ex_doc_toggle_task(ExDoc *d, size_t index, int expect) {
    const ExBuffer *b = ex_doc_buffer(d);
    size_t len = ex_buffer_size(b), got;
    char *text, st;
    ExMd *md;
    TaskFind f;
    int ok = 0;
    text = malloc(len + 1);
    if (!text) return 0;
    got = ex_buffer_read(b, 0, text, len);
    md = ex_md_create();
    if (!md) { free(text); return 0; }
    ex_md_tokenize(md, text, got);
    memset(&f, 0, sizeof f);
    f.want = index;
    ex_md_visit(md, 0, got, task_find_cb, &f);
    if (f.found && f.box + 3 <= got) {
        st = text[f.box + 1];
        if (!expect || (expect == 1 && st == ' ') || (expect == 2 && (st == 'x' || st == 'X'))) ok = ex_doc_toggle_task_at(d, f.box);
    }
    ex_md_free(md);
    free(text);
    return ok;
}
