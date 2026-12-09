/* smart_typing: the typing helpers of docs/formats.md ("Typing helpers: smart lists and auto-pairing"): Enter in lists and quotes,
 * pairing of brackets, quotes and Markdown marks, typing over a closer and Backspace between a pair; then the same through the editor
 * (one key at a time, as typed), including what must NOT happen: plain fields, code blocks, several cursors, pasted text, a setting off,
 * and that the `[[` link list still opens and accepts over the closing brackets. Samples mark the caret with \001 and a selection with
 * \002 (start) and \003 (end). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "exhaust_editor.h"
#include "exhaust_render.h"
#include "exhaust_text.h"

static int failures;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

static ExDoc *doc_from(const char *marked) {
    char *plain = malloc(strlen(marked) + 1);
    size_t n = 0, a = 0, h = 0;
    int have_sel = 0;
    const char *p;
    ExDoc *d;
    ExSel s;
    for (p = marked; *p; p++) {
        if (*p == '\001') { a = h = n; }
        else if (*p == '\002') { a = n; have_sel = 1; }
        else if (*p == '\003') { h = n; have_sel = 1; }
        else plain[n++] = *p;
    }
    (void)have_sel;
    d = ex_doc_create(plain, n);
    s.anchor = a; s.head = h;
    ex_doc_set_selections(d, &s, 1);
    free(plain);
    return d;
}

static char *render(ExDoc *d) {
    size_t len, i, w = 0;
    ExSel s = ex_doc_sel(d, 0);
    char *t = ex_buffer_text(ex_doc_buffer(d), &len), *out = malloc(len + 8);
    for (i = 0; i <= len; i++) {
        if (s.anchor == s.head && i == s.head) out[w++] = '\001';
        else if (s.anchor != s.head && i == s.anchor) out[w++] = '\002';
        else if (s.anchor != s.head && i == s.head) out[w++] = '\003';
        if (i < len) out[w++] = t[i];
    }
    out[w] = 0;
    free(t);
    return out;
}

static void show(const char *s) {
    for (; *s; s++) { if (*s == '\001') fputs("<>", stderr); else if (*s == '\002') fputs("<<", stderr); else if (*s == '\003') fputs(">>", stderr); else if (*s == '\n') fputs("\\n", stderr); else fputc(*s, stderr); }
}

static const ExSmartOptions ALL = { 1, 1, 1 };
static const ExSmartOptions ExSmartNoLists = { 0, 1, 1 };

/* kind: 'e' Enter, 't' typed character, 'b' backspace */
static void expect(char kind, const char *before, const char *typed, const char *after, int handled) {
    ExDoc *d = doc_from(before);
    int got = 0;
    char *out;
    if (kind == 'e') got = ex_doc_smart_enter(d, 0);
    else if (kind == 't') got = ex_doc_smart_type(d, typed, strlen(typed), &ALL, 0);
    else got = ex_doc_smart_backspace(d, &ALL, 0);
    out = render(d);
    if (got != handled || strcmp(out, after) != 0) {
        fprintf(stderr, "%s: ", kind == 'e' ? "Enter" : kind == 't' ? "type" : "Backspace");
        show(before); fprintf(stderr, " %s -> ", typed ? typed : ""); show(out); fprintf(stderr, " (handled %d), wanted ", got); show(after); fprintf(stderr, " (handled %d)\n", handled);
        failures++;
    }
    free(out);
    ex_doc_free(d);
}

static void lists(void) {
    /* bullets keep their character and their blanks */
    expect('e', "- one\001", NULL, "- one\n- \001", 1);
    expect('e', "* one\001", NULL, "* one\n* \001", 1);
    expect('e', "+ one\001", NULL, "+ one\n+ \001", 1);
    expect('e', "  - nested\001", NULL, "  - nested\n  - \001", 1);
    expect('e', "\t- tab\001", NULL, "\t- tab\n\t- \001", 1);
    expect('e', "-   wide\001", NULL, "-   wide\n-   \001", 1);
    /* numbers count up, and keep their delimiter */
    expect('e', "1. a\001", NULL, "1. a\n2. \001", 1);
    expect('e', "9) a\001", NULL, "9) a\n10) \001", 1);
    /* tasks start unchecked */
    expect('e', "- [ ] todo\001", NULL, "- [ ] todo\n- [ ] \001", 1);
    expect('e', "- [x] done\001", NULL, "- [x] done\n- [ ] \001", 1);
    expect('e', "1. [X] done\001", NULL, "1. [X] done\n2. [ ] \001", 1);
    /* the text after the caret moves to the new item */
    expect('e', "- on\001e more", NULL, "- on\n- \001e more", 1);
    expect('e', "- \001all of it", NULL, "- \n- \001all of it", 1);
    /* a selection is replaced */
    expect('e', "- a\002bc\003d", NULL, "- a\n- \001d", 1);
    /* an empty item leaves the list: out one level when nested, else the marker goes */
    expect('e', "- one\n- \001", NULL, "- one\n\001", 1);
    expect('e', "- one\n  - \001", NULL, "- one\n- \001", 1);
    expect('e', "- one\n\t- \001", NULL, "- one\n- \001", 1);
    expect('e', "- one\n        - \001", NULL, "- one\n    - \001", 1);
    expect('e', "- [ ] \001", NULL, "\001", 1);
    expect('e', "1. \001", NULL, "\001", 1);
    expect('e', "- one\n-   \001  ", NULL, "- one\n\001", 1);
    /* not a list: a plain line break, so the editor types the newline */
    expect('e', "text\001", NULL, "text\001", 0);
    expect('e', "-\001", NULL, "-\001", 0);
    expect('e', "-text\001", NULL, "-text\001", 0);
    expect('e', "#hash\001", NULL, "#hash\001", 0);
    expect('e', "2024.\001", NULL, "2024.\001", 0);
    expect('e', "1234567890. a\001", NULL, "1234567890. a\001", 0);
    /* the caret inside the marker or before it */
    expect('e', "\001- one", NULL, "\001- one", 0);
    expect('e', "-\001 one", NULL, "-\001 one", 0);
    /* quotes and callouts */
    expect('e', "> said\001", NULL, "> said\n> \001", 1);
    expect('e', "> > deep\001", NULL, "> > deep\n> > \001", 1);
    expect('e', "> [!note] Title\001", NULL, "> [!note] Title\n> \001", 1);
    expect('e', "> said\n> \001", NULL, "> said\n\001", 1);
    expect('e', "> - item\001", NULL, "> - item\n> - \001", 1);
    expect('e', "> - \001", NULL, "> \001", 1);
    /* CRLF: the caret before the carriage return still sees an empty item */
    expect('e', "- a\r\n- \001\r\nb", NULL, "- a\r\n\001\r\nb", 1);
}

static void pairs(void) {
    expect('t', "\001", "(", "(\001)", 1);
    expect('t', "\001", "[", "[\001]", 1);
    expect('t', "\001", "{", "{\001}", 1);
    expect('t', "a \001", "\"", "a \"\001\"", 1);
    expect('t', "\001 x", "(", "(\001) x", 1);
    expect('t', "(\001)", "[", "([\001])", 1);
    expect('t', "[\001]", "[", "[[\001]]", 1);
    /* not before a word, and a quote not after one */
    expect('t', "\001word", "(", "\001word", 0);
    expect('t', "don\001", "\"", "don\001", 0);
    expect('t', "5\001", "\"", "5\001", 0);
    expect('t', "\"\001", "\"", "\"\001", 0);
    expect('t', "\001", "a", "\001", 0);
    /* type over a closer */
    expect('t', "(a\001)", ")", "(a)\001", 1);
    expect('t', "[[a\001]]", "]", "[[a]\001]", 1);
    expect('t', "\"a\001\"", "\"", "\"a\"\001", 1);
    expect('t', "a\001", ")", "a\001", 0);
    expect('t', "(a\001 )", ")", "(a\001 )", 0);
    /* a selection is wrapped and stays selected */
    expect('t', "a\002bc\003d", "(", "a(\002bc\003)d", 1);
    expect('t', "a\002bc\003d", "\"", "a\"\002bc\003\"d", 1);
    expect('t', "a\002bc\003d", "*", "a*\002bc\003*d", 1);
    expect('t', "a\002bc\003d", "_", "a_\002bc\003_d", 1);
    expect('t', "a\002bc\003d", "~", "a~\002bc\003~d", 1);
    expect('t', "a\002bc\003d", "=", "a=\002bc\003=d", 1);
    expect('t', "a\002bc\003d", "$", "a$\002bc\003$d", 1);
    expect('t', "a\002bc\003d", "`", "a`\002bc\003`d", 1);
    expect('t', "a\003bc\002d", "*", "a*\003bc\002*d", 1);           /* a backwards selection stays backwards */
    /* a mark goes around the text, not the blanks at its ends (`** beta**` is not bold); a bracket takes the selection as it is */
    expect('t', "alpha\002 beta\003 gamma", "*", "alpha *\002beta\003* gamma", 1);
    expect('t', "alpha \002beta \003gamma", "=", "alpha =\002beta\003= gamma", 1);
    expect('t', "a\003\t bc \002d", "*", "a\t *\003bc\002* d", 1);       /* backwards, blanks at both ends */
    expect('t', "a\002  \003d", "*", "a*\002  \003*d", 1);              /* only blanks: as it is */
    expect('t', "alpha\002 beta\003 gamma", "(", "alpha(\002 beta\003) gamma", 1);
    /* the marks do nothing without a selection, except the backtick */
    expect('t', "\001", "*", "\001", 0);
    expect('t', "\001", "_", "\001", 0);
    expect('t', "\001", "`", "`\001`", 1);
    expect('t', "`\001`", "`", "``\001", 1);
    expect('t', "``\001", "`", "``\001", 0);
    expect('t', "a\001", "`", "a\001", 0);
    /* Backspace between a pair */
    expect('b', "(\001)", NULL, "\001", 1);
    expect('b', "[\001]", NULL, "\001", 1);
    expect('b', "{\001}", NULL, "\001", 1);
    expect('b', "\"\001\"", NULL, "\001", 1);
    expect('b', "`\001`", NULL, "\001", 1);
    expect('b', "(a\001)", NULL, "(a\001)", 0);
    expect('b', "(\001", NULL, "(\001", 0);
    expect('b', "(\002a\003)", NULL, "(\002a\003)", 0);
}

/* The helpers are one undo step each. */
static void undo_steps(void) {
    ExDoc *d = doc_from("- a\001");
    char *t;
    ex_doc_smart_enter(d, 0);
    t = ex_buffer_text(ex_doc_buffer(d), NULL); CHECK(strcmp(t, "- a\n- ") == 0); free(t);
    CHECK(ex_doc_undo(d));
    t = ex_buffer_text(ex_doc_buffer(d), NULL); CHECK(strcmp(t, "- a") == 0); free(t);
    ex_doc_free(d);
    d = doc_from("a\002bc\003d");
    ex_doc_smart_type(d, "(", 1, &ALL, 0);
    CHECK(ex_doc_undo(d));
    t = ex_buffer_text(ex_doc_buffer(d), NULL); CHECK(strcmp(t, "abcd") == 0); free(t);
    ex_doc_free(d);
}

/* ---- task boxes (GitHub issue 7): a click flips one box, one undo step ---- */

static void task_boxes(void) {
    ExDoc *d = doc_from("# T\n\n- [ ] one\n- [x] two\n\n```\n- [ ] not a task\n```\n\n1. [X] three\n- [?] four\n");
    char *t;
    CHECK(!ex_doc_toggle_task(d, 4, 0));                                   /* only four boxes: the code block's is none of them */
    CHECK(!ex_doc_toggle_task(d, 0, 2));                                   /* the box is open, the caller drew it done: the page is stale, nothing changes */
    CHECK(ex_doc_toggle_task(d, 0, 1));
    t = ex_buffer_text(ex_doc_buffer(d), NULL); CHECK(strstr(t, "- [x] one\n- [x] two\n") != NULL); free(t);
    CHECK(ex_doc_toggle_task(d, 1, 2));
    t = ex_buffer_text(ex_doc_buffer(d), NULL); CHECK(strstr(t, "- [x] one\n- [ ] two\n") != NULL && strstr(t, "- [ ] not a task") != NULL); free(t);
    CHECK(ex_doc_toggle_task(d, 2, 0));                                    /* [X] becomes [ ] */
    CHECK(ex_doc_toggle_task(d, 3, 0));                                    /* [?] becomes [x] */
    t = ex_buffer_text(ex_doc_buffer(d), NULL); CHECK(strstr(t, "1. [ ] three\n- [x] four\n") != NULL); free(t);
    CHECK(ex_doc_undo(d));                                                 /* one step each */
    t = ex_buffer_text(ex_doc_buffer(d), NULL); CHECK(strstr(t, "1. [ ] three\n- [?] four\n") != NULL); free(t);
    ex_doc_free(d);
}

/* ---- through the editor ---- */

static char *text_of(ExEditor *e) { return ex_buffer_text(ex_doc_buffer(ex_editor_doc(e)), NULL); }
static void type(ExEditor *e, const char *s) { for (; *s; s++) ex_editor_text_input(e, s, 1); }

static ExEditor *new_editor(ExRenderer *r, const char *text, ExEditorMode mode, const ExSmartOptions *o) {
    ExDoc *d = ex_doc_create(text, strlen(text));
    ExEditor *e = ex_editor_create(d);
    ex_editor_set_font(e, ex_font_builtin(ex_renderer_fonts(r), EX_FONT_UI_REGULAR), 16.0f, 150);
    ex_editor_set_viewport(e, 0, 0, 800, 600);
    ex_editor_set_mode(e, mode);
    if (o) ex_editor_set_smart(e, o);
    ex_doc_set_caret(d, strlen(text));
    return e;
}
static void free_editor(ExEditor *e) { ExDoc *d = ex_editor_doc(e); ex_editor_free(e); ex_doc_free(d); }

static size_t suggest(void *u, const char *q, ExLinkSuggestion *out, size_t max) {
    (void)u; (void)q; (void)max;
    strcpy(out[0].label, "Target"); strcpy(out[0].insert, "Target"); out[0].detail[0] = 0;
    return 1;
}

/* W8: an item that names a file, and the application's hook that writes its link the way the settings ask */
static size_t suggest_kind(void *u, const char *q, ExLinkSuggestion *out, size_t max) {
    (void)u; (void)q; (void)max;
    memset(&out[0], 0, sizeof out[0]);
    strcpy(out[0].label, "Target"); strcpy(out[0].insert, "Target"); out[0].kind = 1; strcpy(out[0].path, "Folder/Target.md");
    return 1;
}
static int fmt_calls;
static int fmt_md(void *u, const ExLinkSuggestion *it, char *out, size_t cap, int *whole) { (void)u; fmt_calls++; snprintf(out, cap, "[%s](%s)", it->label, it->path); *whole = 1; return 1; }
static int fmt_wiki(void *u, const ExLinkSuggestion *it, char *out, size_t cap, int *whole) { (void)u; (void)it; fmt_calls++; snprintf(out, cap, "Folder/Target"); *whole = 0; return 1; }
static int fmt_none(void *u, const ExLinkSuggestion *it, char *out, size_t cap, int *whole) { (void)u; (void)it; (void)out; (void)cap; fmt_calls++; *whole = 0; return 0; }

static char *clip_plain(void *u) { (void)u; char *s = malloc(6); strcpy(s, "plain"); return s; }
static char *clip_url(void *u) { (void)u; char *s = malloc(40); strcpy(s, "https://example.com/a?b=1\n"); return s; }
static void clip_set(void *u, const char *t) { (void)u; (void)t; }
static char *html_md(void *u) { int *called = u; (*called)++; char *s = malloc(8); strcpy(s, "**web**"); return s; }

/* paste_html_as_markdown: a plain paste takes the Markdown made from the clipboard's formatted text; Paste without formatting and a setting that is off take the text. */
static void html_paste_cases(ExRenderer *r) {
    ExClipboard cb;
    int called = 0;
    ExEditor *e;
    char *t;
    cb.get = clip_plain; cb.set = clip_set; cb.user = NULL;
    e = new_editor(r, "", EX_EDITOR_LIVE, NULL);
    ex_editor_set_clipboard(e, &cb);
    ex_editor_perform(e, r, EX_ACT_PASTE, 0);                                 /* no hook: the text */
    t = text_of(e); CHECK(strcmp(t, "plain") == 0); free(t);
    ex_editor_set_html_paste(e, html_md, &called);
    ex_editor_perform(e, r, EX_ACT_PASTE, 0);
    t = text_of(e); CHECK(strcmp(t, "plain**web**") == 0); CHECK(called == 1); free(t);
    ex_editor_perform(e, r, EX_ACT_PASTE_PLAIN, 0);                           /* without formatting: the hook is not asked */
    t = text_of(e); CHECK(strcmp(t, "plain**web**plain") == 0); CHECK(called == 1); free(t);
    ex_editor_set_html_paste(e, NULL, NULL);
    ex_editor_perform(e, r, EX_ACT_PASTE, 0);
    t = text_of(e); CHECK(strcmp(t, "plain**web**plainplain") == 0); free(t);
    free_editor(e);
    e = new_editor(r, "", EX_EDITOR_PLAIN, NULL);                             /* a plain field takes the text even when the hook is set */
    ex_editor_set_clipboard(e, &cb);
    ex_editor_set_html_paste(e, html_md, &called);
    ex_editor_perform(e, r, EX_ACT_PASTE, 0);
    t = text_of(e); CHECK(strcmp(t, "plain") == 0); CHECK(called == 1); free(t);
    free_editor(e);
}

/* paste_url_on_selection: a web address over selected words makes a link of them */
static void url_paste_cases(ExRenderer *r) {
    ExClipboard cb;
    ExEditor *e;
    ExSmartOptions o = { 0, 0, 0, 1 }, off = { 0, 0, 0, 0 };
    char *t;
    cb.get = clip_url; cb.set = clip_set; cb.user = NULL;
    e = new_editor(r, "see the docs here", EX_EDITOR_LIVE, &o);
    ex_editor_set_clipboard(e, &cb);
    { ExSel s; s.anchor = 4; s.head = 12; ex_doc_set_selections(ex_editor_doc(e), &s, 1); }       /* "the docs" */
    ex_editor_perform(e, r, EX_ACT_PASTE, 0);
    t = text_of(e); CHECK(strcmp(t, "see [the docs](https://example.com/a?b=1) here") == 0); free(t);
    CHECK(ex_doc_sel(ex_editor_doc(e), 0).head == strlen("see [the docs](https://example.com/a?b=1)"));
    CHECK(ex_doc_undo(ex_editor_doc(e)) == 1);
    t = text_of(e); CHECK(strcmp(t, "see the docs here") == 0); free(t);
    { ExSel s; s.anchor = 4; s.head = 12; ex_doc_set_selections(ex_editor_doc(e), &s, 1); }
    ex_editor_perform(e, r, EX_ACT_PASTE_PLAIN, 0);                           /* without formatting: the address replaces the words */
    t = text_of(e); CHECK(strcmp(t, "see https://example.com/a?b=1\n here") == 0); free(t);
    free_editor(e);
    e = new_editor(r, "words", EX_EDITOR_LIVE, &o);                           /* nothing selected: the address as it is */
    ex_editor_set_clipboard(e, &cb);
    ex_editor_perform(e, r, EX_ACT_PASTE, 0);
    t = text_of(e); CHECK(strncmp(t, "wordshttps://example.com/a?b=1", 30) == 0 && strchr(t, '[') == NULL); free(t);
    free_editor(e);
    e = new_editor(r, "words", EX_EDITOR_LIVE, &off);                         /* setting off */
    ex_editor_set_clipboard(e, &cb);
    { ExSel s; s.anchor = 0; s.head = 5; ex_doc_set_selections(ex_editor_doc(e), &s, 1); }
    ex_editor_perform(e, r, EX_ACT_PASTE, 0);
    t = text_of(e); CHECK(strchr(t, '[') == NULL); free(t);
    free_editor(e);
}

/* the placeholder of an empty note */
static void placeholder_cases(ExRenderer *r) {
    ExEditor *e = new_editor(r, "", EX_EDITOR_LIVE, NULL);
    CHECK(!ex_editor_placeholder_visible(e));
    ex_editor_set_placeholder(e, "Start writing");
    CHECK(ex_editor_placeholder_visible(e));
    ex_editor_text_input(e, "a", 1);
    CHECK(!ex_editor_placeholder_visible(e));
    free_editor(e);
    e = new_editor(r, "", EX_EDITOR_PLAIN, NULL);                              /* a plain field (the title) never shows it */
    ex_editor_set_placeholder(e, "Start writing");
    CHECK(!ex_editor_placeholder_visible(e));
    free_editor(e);
}

static void editor_cases(ExRenderer *r) {
    ExEditor *e;
    char *t;
    ExSmartOptions off = { 0, 0, 0 }, lists_only = { 1, 0, 0 };

    /* typing a list, as the keys arrive */
    e = new_editor(r, "", EX_EDITOR_LIVE, &ALL);
    type(e, "- one"); ex_editor_key(e, r, EX_KEY_ENTER, 0); type(e, "two"); ex_editor_key(e, r, EX_KEY_ENTER, 0);
    ex_editor_key(e, r, EX_KEY_ENTER, 0);                                    /* the empty item ends the list */
    type(e, "after");
    t = text_of(e); CHECK(strcmp(t, "- one\n- two\nafter") == 0); free(t);
    free_editor(e);

    /* source mode too; a numbered list */
    e = new_editor(r, "", EX_EDITOR_SOURCE, &ALL);
    type(e, "1. a"); ex_editor_key(e, r, EX_KEY_ENTER, 0); type(e, "b");
    t = text_of(e); CHECK(strcmp(t, "1. a\n2. b") == 0); free(t);
    free_editor(e);

    /* plain fields (the title, the find bar) never use the helpers, even when told to */
    e = new_editor(r, "", EX_EDITOR_PLAIN, &ALL);
    type(e, "- a"); ex_editor_key(e, r, EX_KEY_ENTER, 0); type(e, "(");
    t = text_of(e); CHECK(strcmp(t, "- a\n(") == 0); free(t);
    free_editor(e);

    /* the settings off: Enter and "(" type as they always did */
    e = new_editor(r, "", EX_EDITOR_LIVE, &off);
    type(e, "- a"); ex_editor_key(e, r, EX_KEY_ENTER, 0); type(e, "(");
    t = text_of(e); CHECK(strcmp(t, "- a\n(") == 0); free(t);
    free_editor(e);
    e = new_editor(r, "", EX_EDITOR_LIVE, &lists_only);                     /* lists on, brackets off */
    type(e, "(");
    t = text_of(e); CHECK(strcmp(t, "(") == 0); free(t);
    free_editor(e);

    /* a code block is literal: no continuation, no backtick pair */
    e = new_editor(r, "```\n- in code\n```", EX_EDITOR_LIVE, &ALL);
    ex_doc_set_caret(ex_editor_doc(e), 13);
    ex_editor_key(e, r, EX_KEY_ENTER, 0);
    t = text_of(e); CHECK(strcmp(t, "```\n- in code\n\n```") == 0); free(t);
    type(e, "`");
    t = text_of(e); CHECK(strcmp(t, "```\n- in code\n`\n```") == 0); free(t);
    type(e, "(");                                                           /* brackets still pair: they are code too */
    t = text_of(e); CHECK(strcmp(t, "```\n- in code\n`()\n```") == 0); free(t);
    free_editor(e);

    /* front matter is literal */
    e = new_editor(r, "---\ntags:\n- a\n---\ntext", EX_EDITOR_LIVE, &ALL);
    ex_doc_set_caret(ex_editor_doc(e), 13);
    ex_editor_key(e, r, EX_KEY_ENTER, 0);
    t = text_of(e); CHECK(strcmp(t, "---\ntags:\n- a\n\n---\ntext") == 0); free(t);
    free_editor(e);

    /* more than one character at once (a paste, an IME commit) is typed as it is */
    e = new_editor(r, "", EX_EDITOR_LIVE, &ALL);
    ex_editor_text_input(e, "(a", 2);
    t = text_of(e); CHECK(strcmp(t, "(a") == 0); free(t);
    free_editor(e);

    /* several cursors: no helpers */
    e = new_editor(r, "a\nb", EX_EDITOR_LIVE, &ALL);
    ex_doc_set_caret(ex_editor_doc(e), 1);
    ex_doc_add_cursor(ex_editor_doc(e), 3);
    type(e, "(");
    t = text_of(e); CHECK(strcmp(t, "a(\nb(") == 0); free(t);
    free_editor(e);

    /* Backspace removes both of an empty pair, and a second one works on what is left */
    e = new_editor(r, "", EX_EDITOR_LIVE, &ALL);
    type(e, "[[");
    t = text_of(e); CHECK(strcmp(t, "[[]]") == 0); free(t);
    ex_editor_key(e, r, EX_KEY_BACKSPACE, 0);
    t = text_of(e); CHECK(strcmp(t, "[]") == 0); free(t);
    ex_editor_key(e, r, EX_KEY_BACKSPACE, 0);
    t = text_of(e); CHECK(strcmp(t, "") == 0); free(t);
    free_editor(e);

    /* the link list: "[[" gives "[[]]" with the list open; accepting an item lands after the brackets, and nothing is doubled */
    e = new_editor(r, "", EX_EDITOR_LIVE, &ALL);
    ex_editor_set_link_suggest(e, suggest, NULL);
    type(e, "[[Tar");
    t = text_of(e); CHECK(strcmp(t, "[[Tar]]") == 0); free(t);
    CHECK(ex_editor_link_suggest_open(e));
    ex_editor_key(e, r, EX_KEY_ENTER, 0);
    t = text_of(e); CHECK(strcmp(t, "[[Target]]") == 0); free(t);
    CHECK(ex_doc_sel(ex_editor_doc(e), 0).head == strlen("[[Target]]"));
    CHECK(!ex_editor_link_suggest_open(e));
    free_editor(e);

    /* W8: the hook writes the chosen link. A Markdown link replaces the two brackets typed and the pair written with them; a wikilink's inside goes between them; a hook that says no, and an item
     * that names nothing, leave the item's own text */
    e = new_editor(r, "see ", EX_EDITOR_LIVE, &ALL);
    ex_editor_set_link_suggest(e, suggest_kind, NULL);
    ex_editor_set_link_format(e, fmt_md, NULL);
    ex_doc_set_caret(ex_editor_doc(e), 4);
    type(e, "[[Tar");
    t = text_of(e); CHECK(strcmp(t, "see [[Tar]]") == 0); free(t);
    fmt_calls = 0;
    ex_editor_key(e, r, EX_KEY_ENTER, 0);
    t = text_of(e); CHECK(strcmp(t, "see [Target](Folder/Target.md)") == 0); free(t);
    CHECK(fmt_calls == 1 && ex_doc_sel(ex_editor_doc(e), 0).head == strlen("see [Target](Folder/Target.md)") && !ex_editor_link_suggest_open(e));
    free_editor(e);
    e = new_editor(r, "", EX_EDITOR_LIVE, &ALL);
    ex_editor_set_link_suggest(e, suggest_kind, NULL);
    ex_editor_set_link_format(e, fmt_wiki, NULL);
    type(e, "[[Tar");
    ex_editor_key(e, r, EX_KEY_ENTER, 0);
    t = text_of(e); CHECK(strcmp(t, "[[Folder/Target]]") == 0); free(t);
    CHECK(ex_doc_sel(ex_editor_doc(e), 0).head == strlen("[[Folder/Target]]"));
    free_editor(e);
    e = new_editor(r, "", EX_EDITOR_LIVE, &ALL);
    ex_editor_set_link_suggest(e, suggest_kind, NULL);
    ex_editor_set_link_format(e, fmt_none, NULL);
    type(e, "[[Tar");
    ex_editor_key(e, r, EX_KEY_ENTER, 0);
    t = text_of(e); CHECK(strcmp(t, "[[Target]]") == 0); free(t);
    free_editor(e);
    e = new_editor(r, "", EX_EDITOR_LIVE, &ALL);
    ex_editor_set_link_suggest(e, suggest, NULL);                              /* kind 0: the hook is not asked */
    ex_editor_set_link_format(e, fmt_md, NULL);
    fmt_calls = 0;
    type(e, "[[Tar");
    ex_editor_key(e, r, EX_KEY_ENTER, 0);
    t = text_of(e); CHECK(strcmp(t, "[[Target]]") == 0 && fmt_calls == 0); free(t);
    free_editor(e);
    /* the address list after "](" is never a whole link, whatever the hook says */
    e = new_editor(r, "", EX_EDITOR_LIVE, &ALL);
    ex_editor_set_link_suggest(e, suggest_kind, NULL);
    ex_editor_set_link_format(e, fmt_md, NULL);
    type(e, "[t](");
    ex_editor_key(e, r, EX_KEY_ENTER, 0);
    t = text_of(e); CHECK(strstr(t, "[t](") == t && strstr(t, "[Target](Folder/Target.md)") && t[0] == '[' && strchr(t, ')') != NULL); free(t);
    free_editor(e);

    /* typing the closing brackets by hand moves over the ones that are there */
    e = new_editor(r, "", EX_EDITOR_LIVE, &ALL);
    type(e, "[[a]]");
    t = text_of(e); CHECK(strcmp(t, "[[a]]") == 0); free(t);
    CHECK(ex_doc_sel(ex_editor_doc(e), 0).head == 5);
    free_editor(e);

    /* a Markdown link: "](" gives "()" and the address list accepts over the ")" */
    e = new_editor(r, "", EX_EDITOR_LIVE, &ALL);
    type(e, "[t](");
    t = text_of(e); CHECK(strcmp(t, "[t]()") == 0); free(t);
    free_editor(e);

    /* Tab and Shift+Tab move a list item in and out; elsewhere Tab types a tab and Shift+Tab does nothing */
    e = new_editor(r, "- a\n- b", EX_EDITOR_LIVE, &ALL);
    ex_editor_key(e, r, EX_KEY_TAB, 0);
    t = text_of(e); CHECK(strcmp(t, "- a\n\t- b") == 0); free(t);
    ex_editor_key(e, r, EX_KEY_TAB, EX_MOD_SHIFT);
    t = text_of(e); CHECK(strcmp(t, "- a\n- b") == 0); free(t);
    ex_editor_key(e, r, EX_KEY_TAB, EX_MOD_SHIFT);                          /* already at the top: nothing */
    t = text_of(e); CHECK(strcmp(t, "- a\n- b") == 0); free(t);
    CHECK(ex_doc_undo(ex_editor_doc(e)) == 1);
    free_editor(e);
    e = new_editor(r, "plain", EX_EDITOR_LIVE, &ALL);
    ex_editor_key(e, r, EX_KEY_TAB, 0);
    t = text_of(e); CHECK(strcmp(t, "plain\t") == 0); free(t);
    ex_editor_key(e, r, EX_KEY_TAB, EX_MOD_SHIFT);
    t = text_of(e); CHECK(strcmp(t, "plain\t") == 0); free(t);
    free_editor(e);
    e = new_editor(r, "- a", EX_EDITOR_LIVE, &off);                         /* smart lists off: a tab is typed */
    ex_editor_key(e, r, EX_KEY_TAB, 0);
    t = text_of(e); CHECK(strcmp(t, "- a\t") == 0); free(t);
    free_editor(e);

    /* one undo takes back one helper step */
    e = new_editor(r, "", EX_EDITOR_LIVE, &ALL);
    type(e, "- a"); ex_editor_key(e, r, EX_KEY_ENTER, 0);
    CHECK(ex_doc_undo(ex_editor_doc(e)));
    t = text_of(e); CHECK(strcmp(t, "- a") == 0); free(t);
    free_editor(e);
}


/* ---- W4: numbers that follow the edit, several cursors, apostrophes, and what the caret is in ---- */

static void renumber_cases(void) {
    /* Enter starts a new numbered item: the items after it that were consecutive move down one */
    expect('e', "1. a\001\n2. b\n3. c", NULL, "1. a\n2. \001\n3. b\n4. c", 1);
    expect('e', "1. a\n2. b\001\n3. c", NULL, "1. a\n2. b\n3. \001\n4. c", 1);
    expect('e', "1. a\n2. b\n3. c\001", NULL, "1. a\n2. b\n3. c\n4. \001", 1);
    /* only the items that were in step: a gap stops it, and a list with every number the same is left alone */
    expect('e', "1. a\001\n2. b\n5. c", NULL, "1. a\n2. \001\n3. b\n5. c", 1);
    expect('e', "1. a\001\n1. b\n1. c", NULL, "1. a\n2. \001\n1. b\n1. c", 1);
    expect('e', "3. a\001\n4. b", NULL, "3. a\n4. \001\n5. b", 1);                   /* the first number is the author's */
    /* children, text under an item and blank lines do not end the list; another kind of item, a shallower line and text do */
    expect('e', "1. a\001\n   - x\n2. b", NULL, "1. a\n2. \001\n   - x\n3. b", 1);
    expect('e', "1. a\001\n   text\n2. b", NULL, "1. a\n2. \001\n   text\n3. b", 1);
    expect('e', "1. a\001\n\n2. b", NULL, "1. a\n2. \001\n\n3. b", 1);
    expect('e', "1. a\001\n2. b\n- bullet\n3. c", NULL, "1. a\n2. \001\n3. b\n- bullet\n3. c", 1);
    expect('e', "1. a\001\n2. b\ntext\n3. c", NULL, "1. a\n2. \001\n3. b\ntext\n3. c", 1);
    expect('e', "1. a\001\n2) b", NULL, "1. a\n2. \001\n2) b", 1);                   /* another delimiter is another list */
    /* a nested list renumbers its own level only; a quote its own marks */
    expect('e', "1. a\n   1. x\001\n   2. y\n2. b", NULL, "1. a\n   1. x\n   2. \001\n   3. y\n2. b", 1);
    expect('e', "> 1. a\001\n> 2. b\n2. c", NULL, "> 1. a\n> 2. \001\n> 3. b\n2. c", 1);
    expect('e', "9. a\001\n10. b", NULL, "9. a\n10. \001\n11. b", 1);                 /* a longer number */
    /* an empty numbered item leaves the list: the ones after it close the gap */
    expect('e', "1. a\n2. \001\n3. b\n4. c", NULL, "1. a\n\001\n2. b\n3. c", 1);
    expect('e', "1. \001\n2. b", NULL, "\001\n1. b", 1);
    expect('e', "1. a\n2. \001\n5. b", NULL, "1. a\n\001\n5. b", 1);                  /* out of step: left as it was */
    /* the numbers are part of the edit's undo step */
    {
        ExDoc *d = doc_from("1. a\001\n2. b\n3. c");
        char *t;
        ex_doc_smart_enter(d, 0);
        t = ex_buffer_text(ex_doc_buffer(d), NULL); CHECK(strcmp(t, "1. a\n2. \n3. b\n4. c") == 0); free(t);
        CHECK(ex_doc_undo(d));
        t = ex_buffer_text(ex_doc_buffer(d), NULL); CHECK(strcmp(t, "1. a\n2. b\n3. c") == 0); free(t);
        CHECK(ex_doc_redo(d));
        t = ex_buffer_text(ex_doc_buffer(d), NULL); CHECK(strcmp(t, "1. a\n2. \n3. b\n4. c") == 0); free(t);
        CHECK(ex_doc_sel(d, 0).head == 8);                                              /* the caret is in the new item, after a redo too */
        CHECK(ex_doc_undo(d) && ex_doc_undo(d) == 0);                                   /* nothing else was left behind */
        ex_doc_free(d);
    }
}

/* Enter with several cursors, one undo step */
static void multi_enter(void) {
    ExDoc *d;
    ExSel s[2];
    char *t;
    d = ex_doc_create("- a\n- b", 7);
    s[0].anchor = s[0].head = 3; s[1].anchor = s[1].head = 7;
    ex_doc_set_selections(d, s, 2);
    CHECK(ex_doc_smart_enter(d, 0) == 1);
    t = ex_buffer_text(ex_doc_buffer(d), NULL); CHECK(strcmp(t, "- a\n- \n- b\n- ") == 0); free(t);
    CHECK(ex_doc_sel_count(d) == 2 && ex_doc_sel(d, 0).head == 6 && ex_doc_sel(d, 1).head == 13);
    CHECK(ex_doc_undo(d));
    t = ex_buffer_text(ex_doc_buffer(d), NULL); CHECK(strcmp(t, "- a\n- b") == 0); free(t);
    ex_doc_free(d);
    /* a cursor on a line that is not in a list breaks its line; one on an empty item leaves the list */
    d = ex_doc_create("- a\nplain\n- ", 12);
    s[0].anchor = s[0].head = 3; s[1].anchor = s[1].head = 12;
    ex_doc_set_selections(d, s, 2);
    CHECK(ex_doc_smart_enter(d, 0) == 1);
    t = ex_buffer_text(ex_doc_buffer(d), NULL); CHECK(strcmp(t, "- a\n- \nplain\n") == 0); free(t);
    ex_doc_free(d);
    /* no cursor on a list line: the editor types the line breaks */
    d = ex_doc_create("a\nb", 3);
    s[0].anchor = s[0].head = 1; s[1].anchor = s[1].head = 3;
    ex_doc_set_selections(d, s, 2);
    CHECK(ex_doc_smart_enter(d, 0) == 0);
    t = ex_buffer_text(ex_doc_buffer(d), NULL); CHECK(strcmp(t, "a\nb") == 0); free(t);
    ex_doc_free(d);
    /* in code: left to the editor, which says so */
    d = ex_doc_create("- a\n- b", 7);
    s[0].anchor = s[0].head = 3; s[1].anchor = s[1].head = 7;
    ex_doc_set_selections(d, s, 2);
    CHECK(ex_doc_smart_enter(d, 1) == 0);
    ex_doc_free(d);
    /* with several cursors nothing is renumbered */
    d = ex_doc_create("1. a\n2. b", 9);
    s[0].anchor = s[0].head = 4; s[1].anchor = s[1].head = 9;
    ex_doc_set_selections(d, s, 2);
    CHECK(ex_doc_smart_enter(d, 0) == 1);
    t = ex_buffer_text(ex_doc_buffer(d), NULL); CHECK(strcmp(t, "1. a\n2. \n2. b\n3. ") == 0); free(t);
    ex_doc_free(d);
}

static void apostrophes(void) {
    expect('t', "a \001", "'", "a '\001'", 1);
    expect('t', "\001", "'", "'\001'", 1);
    expect('t', "(\001)", "'", "('\001')", 1);
    expect('t', "don\001", "'", "don\001", 0);                                       /* an apostrophe in a word */
    expect('t', "5\001", "'", "5\001", 0);
    expect('t', "'\001", "'", "'\001", 0);                                            /* not two in a row */
    expect('t', "(a)\001", "'", "(a)\001", 0);                                        /* (a)'s */
    expect('t', "\\\001", "'", "\\\001", 0);                                          /* escaped */
    expect('t', "don\001't", "'", "don\001't", 0);
    expect('t', "'a\001'", "'", "'a'\001", 1);                                        /* the closing one is typed over */
    expect('t', "don't 'x\001'", "'", "don't 'x'\001", 1);                           /* the apostrophe of don't does not count */
    expect('t', "a\002bc\003d", "'", "a'\002bc\003'd", 1);                            /* a selection is wrapped */
    expect('b', "'\001'", NULL, "\001", 1);
    expect('b', "'a\001'", NULL, "'a\001'", 0);
    expect('t', "a \001", "\"", "a \"\001\"", 1);                                     /* the double quote is as before */
    expect('t', "'\001", "\"", "'\001", 0);                                           /* but not after an apostrophe or a backslash */
    expect('t', "\\\001", "\"", "\\\001", 0);
}

static void w4_editor_cases(ExRenderer *r) {
    ExEditor *e;
    char *t;
    /* Tab and Shift+Tab move one numbered item and the numbers follow, as one undo step */
    e = new_editor(r, "1. a\n2. b\n3. c", EX_EDITOR_LIVE, &ALL);
    ex_doc_set_caret(ex_editor_doc(e), 8);                                           /* in "b" */
    ex_editor_key(e, r, EX_KEY_TAB, 0);
    t = text_of(e); CHECK(strcmp(t, "1. a\n\t1. b\n2. c") == 0); free(t);
    ex_editor_key(e, r, EX_KEY_TAB, EX_MOD_SHIFT);
    t = text_of(e); CHECK(strcmp(t, "1. a\n2. b\n3. c") == 0); free(t);              /* back to what it was */
    CHECK(ex_doc_undo(ex_editor_doc(e)));
    t = text_of(e); CHECK(strcmp(t, "1. a\n\t1. b\n2. c") == 0); free(t);            /* one step each way */
    CHECK(ex_doc_undo(ex_editor_doc(e)));
    t = text_of(e); CHECK(strcmp(t, "1. a\n2. b\n3. c") == 0); free(t);
    free_editor(e);
    e = new_editor(r, "1. a\n\t1. x\n2. b\n3. c", EX_EDITOR_LIVE, &ALL);            /* it joins the list beside it at its new level */
    ex_doc_set_caret(ex_editor_doc(e), 15);                                          /* in "b" */
    ex_editor_key(e, r, EX_KEY_TAB, 0);
    t = text_of(e); CHECK(strcmp(t, "1. a\n\t1. x\n\t2. b\n2. c") == 0); free(t);
    free_editor(e);
    e = new_editor(r, "1. a\n\t1. x\n\t2. y\n2. b", EX_EDITOR_LIVE, &ALL);          /* out: it takes the next number up there, and the ones after it follow */
    ex_doc_set_caret(ex_editor_doc(e), 9);                                           /* in "x" */
    ex_editor_key(e, r, EX_KEY_TAB, EX_MOD_SHIFT);
    t = text_of(e); CHECK(strcmp(t, "1. a\n2. x\n\t2. y\n3. b") == 0); free(t);
    free_editor(e);
    e = new_editor(r, "1. a\n2. b", EX_EDITOR_LIVE, &ALL);                          /* the first item moved in has no one before it: 1 */
    ex_doc_set_caret(ex_editor_doc(e), 3);
    ex_editor_key(e, r, EX_KEY_TAB, 0);
    t = text_of(e); CHECK(strcmp(t, "\t1. a\n1. b") == 0); free(t);
    free_editor(e);
    e = new_editor(r, "1. a\n1. b\n1. c", EX_EDITOR_LIVE, &ALL);                    /* every number the same: left alone */
    ex_doc_set_caret(ex_editor_doc(e), 8);
    ex_editor_key(e, r, EX_KEY_TAB, 0);
    t = text_of(e); CHECK(strcmp(t, "1. a\n\t1. b\n1. c") == 0); free(t);
    free_editor(e);

    /* Delete line takes a numbered item out: the numbers after it close the gap, in the same step */
    e = new_editor(r, "1. a\n2. b\n3. c\n4. d", EX_EDITOR_LIVE, &ALL);
    ex_doc_set_caret(ex_editor_doc(e), 7);
    ex_editor_perform(e, r, EX_ACT_DELETE_LINE, 0);
    t = text_of(e); CHECK(strcmp(t, "1. a\n2. c\n3. d") == 0); free(t);
    CHECK(ex_doc_undo(ex_editor_doc(e)));
    t = text_of(e); CHECK(strcmp(t, "1. a\n2. b\n3. c\n4. d") == 0); free(t);
    free_editor(e);
    e = new_editor(r, "1. a\n2. b\n3. c", EX_EDITOR_LIVE, &ALL);                    /* the first one: the list keeps its first number */
    ex_doc_set_caret(ex_editor_doc(e), 1);
    ex_editor_perform(e, r, EX_ACT_DELETE_LINE, 0);
    t = text_of(e); CHECK(strcmp(t, "1. b\n2. c") == 0); free(t);
    free_editor(e);
    e = new_editor(r, "1. a\n2. b\n3. c", EX_EDITOR_LIVE, &ALL);                    /* the last one: nothing after it */
    ex_doc_set_caret(ex_editor_doc(e), 13);
    ex_editor_perform(e, r, EX_ACT_DELETE_LINE, 0);
    t = text_of(e); CHECK(strcmp(t, "1. a\n2. b") == 0); free(t);
    free_editor(e);
    e = new_editor(r, "1. a\n2. b\n3. c", EX_EDITOR_LIVE, &ExSmartNoLists);         /* smart lists off: a plain delete */
    ex_doc_set_caret(ex_editor_doc(e), 7);
    ex_editor_perform(e, r, EX_ACT_DELETE_LINE, 0);
    t = text_of(e); CHECK(strcmp(t, "1. a\n3. c") == 0); free(t);
    free_editor(e);

    /* Enter in the editor with several cursors */
    e = new_editor(r, "- a\n- b", EX_EDITOR_LIVE, &ALL);
    ex_doc_set_caret(ex_editor_doc(e), 3);
    ex_doc_add_cursor(ex_editor_doc(e), 7);
    ex_editor_key(e, r, EX_KEY_ENTER, 0);
    t = text_of(e); CHECK(strcmp(t, "- a\n- \n- b\n- ") == 0); free(t);
    type(e, "x");
    t = text_of(e); CHECK(strcmp(t, "- a\n- x\n- b\n- x") == 0); free(t);
    free_editor(e);
    e = new_editor(r, "```\n- a\n```\n- b", EX_EDITOR_LIVE, &ALL);                  /* one cursor in code: a plain line break for both */
    ex_doc_set_caret(ex_editor_doc(e), 7);
    ex_doc_add_cursor(ex_editor_doc(e), 15);
    ex_editor_key(e, r, EX_KEY_ENTER, 0);
    t = text_of(e); CHECK(strcmp(t, "```\n- a\n\n```\n- b\n") == 0); free(t);
    free_editor(e);

    /* a caret on the empty last line of a note that ends inside an open block is in it: the backtick does not pair; once it is closed it does */
    e = new_editor(r, "```\ncode\n", EX_EDITOR_LIVE, &ALL);
    type(e, "`");
    t = text_of(e); CHECK(strcmp(t, "```\ncode\n`") == 0); free(t);
    free_editor(e);
    e = new_editor(r, "```\n", EX_EDITOR_LIVE, &ALL);                                /* just opened */
    type(e, "`");
    t = text_of(e); CHECK(strcmp(t, "```\n`") == 0); free(t);
    free_editor(e);
    e = new_editor(r, "```\ncode\n```\n", EX_EDITOR_LIVE, &ALL);
    type(e, "`");
    t = text_of(e); CHECK(strcmp(t, "```\ncode\n```\n``") == 0); free(t);
    free_editor(e);
    e = new_editor(r, "$$\nx\n", EX_EDITOR_LIVE, &ALL);
    type(e, "`");
    t = text_of(e); CHECK(strcmp(t, "$$\nx\n`") == 0); free(t);
    free_editor(e);
    e = new_editor(r, "---\ntags: a\n", EX_EDITOR_LIVE, &ALL);                       /* a "---" that is never closed is not front matter: nothing is literal */
    type(e, "`");
    t = text_of(e); CHECK(strcmp(t, "---\ntags: a\n``") == 0); free(t);
    free_editor(e);
    e = new_editor(r, "---\ntags: a\n---\n", EX_EDITOR_LIVE, &ALL);                  /* closed: the empty line after it is ordinary text */
    type(e, "`");
    t = text_of(e); CHECK(strcmp(t, "---\ntags: a\n---\n``") == 0); free(t);
    free_editor(e);
    e = new_editor(r, "%%\nnote\n", EX_EDITOR_LIVE, &ALL);                           /* an open comment block */
    type(e, "`");
    t = text_of(e); CHECK(strcmp(t, "%%\nnote\n`") == 0); free(t);
    free_editor(e);
    e = new_editor(r, "text\n", EX_EDITOR_LIVE, &ALL);                               /* ordinary text: pairs as always */
    type(e, "`");
    t = text_of(e); CHECK(strcmp(t, "text\n``") == 0); free(t);
    free_editor(e);

    /* an input method's commit is typed as it is, even a single "(": never paired; a typed one after it is */
    e = new_editor(r, "", EX_EDITOR_LIVE, &ALL);
    ex_editor_set_composition(e, "x");
    ex_editor_text_input(e, "(", 1);
    t = text_of(e); CHECK(strcmp(t, "(") == 0); free(t);
    type(e, "[");
    t = text_of(e); CHECK(strcmp(t, "([]") == 0); free(t);
    free_editor(e);
    e = new_editor(r, "", EX_EDITOR_LIVE, &ALL);                                     /* a composition that was cancelled commits nothing */
    ex_editor_set_composition(e, "x");
    ex_editor_key(e, r, EX_KEY_ESCAPE, 0);
    type(e, "(");
    t = text_of(e); CHECK(strcmp(t, "()") == 0); free(t);
    free_editor(e);
    e = new_editor(r, "a bc", EX_EDITOR_LIVE, &ALL);                                 /* nor does it wrap a selection */
    { ExSel s; s.anchor = 2; s.head = 4; ex_doc_set_selections(ex_editor_doc(e), &s, 1); }
    ex_editor_set_composition(e, "x");
    ex_editor_text_input(e, "(", 1);
    t = text_of(e); CHECK(strcmp(t, "a (") == 0); free(t);
    free_editor(e);
}

int main(void) {
    ExRenderer *r;
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    SDL_SetHint(SDL_HINT_RENDER_DRIVER, "software");
    r = ex_renderer_create("smart", 800, 600);
    if (!r) return 1;
    lists();
    pairs();
    renumber_cases();
    multi_enter();
    apostrophes();
    undo_steps();
    task_boxes();
    editor_cases(r);
    html_paste_cases(r);
    url_paste_cases(r);
    placeholder_cases(r);
    w4_editor_cases(r);
    ex_renderer_destroy(r);
    if (failures) { fprintf(stderr, "%d check(s) failed\n", failures); return 1; }
    printf("smart_typing: ok\n");
    return 0;
}
