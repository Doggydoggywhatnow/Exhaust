/* QA scripts: checks on the real program by name (see include/exhaust_qa.h and docs/QA.md).
 * This runs only while a developer's script is being played (EXHAUST_SCRIPT): never in a person's session, so the file reads below are allowed on the
 * interface thread. */
#include "exhaust_qa.h"
#include "exhaust_a11y.h"
#include "exhaust_platform.h"
#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define QA_MAX_ARGS 8

struct ExQa {
    ExQaHost h;
    ExA11yTree *tree;
    char err[1600];
    int checks;
    int state_line;          /* the line the state below belongs to */
    uint64_t state_start;    /* when that line was first run */
    int phase;               /* the step of a click (move, down, up ...) */
    float px, py;            /* where that click goes */
    uint64_t node;           /* and on what */
    int scrolls;             /* tries to scroll a target into view */
    char typed[1024][8];     /* text events point here until they are handled */
    size_t ntyped;
};

ExQa *ex_qa_create(const ExQaHost *host) {
    ExQa *q = calloc(1, sizeof *q);
    if (!q) return NULL;
    if (host) q->h = *host;
    q->tree = ex_a11y_create();
    q->state_line = -1;
    if (!q->tree) { free(q); return NULL; }
    return q;
}

void ex_qa_free(ExQa *q) {
    if (!q) return;
    ex_a11y_free(q->tree);
    free(q);
}

const char *ex_qa_error(const ExQa *q) { return q ? q->err : ""; }
int ex_qa_checks(const ExQa *q) { return q ? q->checks : 0; }

static int fail(ExQa *q, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(q->err, sizeof q->err, fmt, ap);
    va_end(ap);
    return EX_QA_FAIL;
}

/* ---- arguments: words, or "quoted text" with \" \\ \n \t ---- */

static int split_args(const char *s, char out[QA_MAX_ARGS][700], int max) {
    int n = 0;
    while (*s && n < max) {
        size_t o = 0;
        while (*s == ' ' || *s == '\t' || *s == '\r') s++;
        if (!*s) break;
        while (*s && *s != ' ' && *s != '\t' && *s != '\r') {   /* a word; a "quoted part" anywhere in it may hold spaces: button:"Graph view" */
            if (*s == '"') {
                s++;
                while (*s && *s != '"') {
                    char c = *s++;
                    if (c == '\\' && *s) { c = *s++; c = c == 'n' ? '\n' : c == 't' ? '\t' : c; }
                    if (o + 1 < 700) out[n][o++] = c;
                }
                if (*s == '"') s++;
            } else { if (o + 1 < 700) out[n][o++] = *s; s++; }
        }
        out[n][o] = 0;
        n++;
    }
    return n;
}

/* The text after the first n words, with escapes, unquoted if it is one quoted string: for type, log and the TEXT of the file checks. */
static void rest_text(const char *s, int skip, char *out, size_t cap) {
    char args[QA_MAX_ARGS][700];
    int i;
    const char *p = s;
    for (i = 0; i < skip; i++) {
        while (*p == ' ' || *p == '\t') p++;
        while (*p && *p != ' ' && *p != '\t') {
            if (*p == '"') { p++; while (*p && *p != '"') { if (*p == '\\' && p[1]) p++; p++; } if (*p) p++; }
            else p++;
        }
    }
    while (*p == ' ' || *p == '\t') p++;
    if (*p == '"' && split_args(p, args, 1) == 1) { snprintf(out, cap, "%s", args[0]); return; }
    {   /* plain text: escapes still work, so a newline can be written as \n */
        size_t o = 0;
        while (*p && *p != '\r' && o + 1 < cap) {
            char c = *p++;
            if (c == '\\' && *p) { c = *p++; c = c == 'n' ? '\n' : c == 't' ? '\t' : c; }
            out[o++] = c;
        }
        out[o] = 0;
    }
}

/* ---- targets ---- */

static int ieq_contains(const char *hay, const char *needle) {
    size_t n = strlen(needle), i, j;
    if (!n) return 1;
    for (i = 0; hay[i]; i++) {
        for (j = 0; j < n && hay[i + j] && tolower((unsigned char)hay[i + j]) == tolower((unsigned char)needle[j]); j++) {}
        if (j == n) return 1;
    }
    return 0;
}

static int role_by_name(const char *s, size_t n) {
    int r;
    for (r = 0; r < EX_A11Y_ROLE_COUNT; r++) {
        const char *rn = ex_a11y_role_name((ExA11yRole)r);
        if (strlen(rn) == n && !strncmp(rn, s, n)) return r;
    }
    if (n == 4 && !strncmp(s, "edit", 4)) return EX_A11Y_TEXT_INPUT;      /* a shorter word for text-input */
    return -1;
}

int ex_qa_target_matches(const char *target, int role, const char *name) {
    const char *colon = strchr(target, ':');
    if (colon) {
        int r = role_by_name(target, (size_t)(colon - target));
        if (r >= 0) { if (r != role) return 0; target = colon + 1; }
    } else if (role_by_name(target, strlen(target)) >= 0 && target[0]) {   /* a bare role: any node of it */
        return role_by_name(target, strlen(target)) == role;
    }
    if (!name) name = "";
    if (target[0] == '~') return ieq_contains(name, target + 1);
    return strcmp(name, target) == 0;
}

static void sync_tree(ExQa *q) {
    ExUi *ui = q->h.ui ? q->h.ui(q->h.user) : NULL;
    ExWidget *root = q->h.root ? q->h.root(q->h.user) : NULL;
    ExWidget *ov = q->h.overlay ? q->h.overlay(q->h.user) : NULL;
    if (ui && root) ex_ui_a11y_sync_with(ui, root, ov, q->tree);
}

/* The index-th match (from 1) in tree order, depth first. */
static uint64_t walk_find(ExQa *q, uint64_t id, const char *target, int focus_only, int *count, int want) {
    ExA11yInfo in;
    size_t i;
    if (!id || ex_a11y_get(q->tree, id, &in) != 0) return 0;
    if (focus_only ? id == ex_a11y_focus(q->tree) : ex_qa_target_matches(target, (int)in.role, in.name)) {
        (*count)++;
        if (want && *count == want) return id;
    }
    for (i = 0; i < in.child_count; i++) {
        uint64_t r = walk_find(q, ex_a11y_child(q->tree, id, i), target, focus_only, count, want);
        if (r) return r;
    }
    return 0;
}

/* Finds a target ("focus", "[role:]name", "...#N"); *count gets the number of matches. 0 when there is none. */
static uint64_t find(ExQa *q, const char *target_in, int *count) {
    char target[700];
    int want = 1, c = 0;
    char *hash;
    snprintf(target, sizeof target, "%s", target_in);
    hash = strrchr(target, '#');
    if (hash && hash[1] && strspn(hash + 1, "0123456789") == strlen(hash + 1)) { want = atoi(hash + 1); *hash = 0; }
    sync_tree(q);
    if (!strcmp(target, "focus")) {
        uint64_t f = ex_a11y_focus(q->tree);
        if (count) *count = f ? 1 : 0;
        return f;
    }
    {
        int total = 0;
        uint64_t r;
        walk_find(q, ex_a11y_root(q->tree), target, 0, &total, 0);
        r = walk_find(q, ex_a11y_root(q->tree), target, 0, &c, want);
        if (count) *count = total;
        return r;
    }
}

static void describe(ExQa *q, uint64_t id, char *out, size_t cap) {
    ExA11yInfo in;
    if (!id || ex_a11y_get(q->tree, id, &in) != 0) { snprintf(out, cap, "(nothing)"); return; }
    snprintf(out, cap, "%s \"%.120s\"", ex_a11y_role_name(in.role), in.name ? in.name : "");
}

/* Names that are close to a target that was not found, to make a failure easy to read. */
static void near_names(ExQa *q, const char *target, char *out, size_t cap) {
    size_t i, n = ex_a11y_count(q->tree), o = 0;
    const char *t = strchr(target, ':') ? strchr(target, ':') + 1 : target;
    char word[64];
    if (*t == '~') t++;
    snprintf(word, sizeof word, "%.*s", (int)(strcspn(t, " #") < 63 ? strcspn(t, " #") : 63), t);
    out[0] = 0;
    if (strlen(word) < 3) return;
    {   /* walk the tree in order, through a small explicit stack */
        uint64_t stack[4096];
        size_t sp = 0;
        int shown = 0;
        if (ex_a11y_root(q->tree)) stack[sp++] = ex_a11y_root(q->tree);
        while (sp && shown < 8) {
            uint64_t id = stack[--sp];
            ExA11yInfo in;
            size_t c;
            if (ex_a11y_get(q->tree, id, &in) != 0) continue;
            if (in.name && in.name[0] && ieq_contains(in.name, word)) {
                o += (size_t)snprintf(out + o, o < cap ? cap - o : 0, "%s%s \"%.60s\"", shown ? ", " : "", ex_a11y_role_name(in.role), in.name);
                if (o >= cap) { out[cap - 1] = 0; return; }
                shown++;
            }
            for (c = in.child_count; c > 0 && sp < 4096; c--) stack[sp++] = ex_a11y_child(q->tree, id, c - 1);
        }
    }
    (void)n; (void)i;
}

static int not_found(ExQa *q, const char *target) {
    char near[700];
    near_names(q, target, near, sizeof near);
    if (near[0]) return fail(q, "no widget matches %s (similar: %s)", target, near);
    return fail(q, "no widget matches %s", target);
}

/* ---- file checks ---- */

static char *read_vault_file(ExQa *q, const char *rel, size_t *len) {
    const char *v = q->h.vault ? q->h.vault(q->h.user) : NULL;
    char full[2600];
    if (!v) return NULL;
    snprintf(full, sizeof full, "%s/%s", v, rel);
    return ex_platform_read_file(full, len);             /* ui-ok: QA scripts only, never in a person's session */
}

static int vault_file_exists(ExQa *q, const char *rel) {
    const char *v = q->h.vault ? q->h.vault(q->h.user) : NULL;
    char full[2600];
    if (!v) return 0;
    snprintf(full, sizeof full, "%s/%s", v, rel);
    return ex_platform_file_exists(full);                /* ui-ok: QA scripts only */
}

static void shorten(const char *s, char *out, size_t cap) {
    size_t o = 0;
    for (; *s && o + 3 < cap; s++) {
        if (*s == '\n') { out[o++] = '\\'; out[o++] = 'n'; }
        else if (*s == '\t') { out[o++] = '\\'; out[o++] = 't'; }
        else out[o++] = *s;
    }
    out[o] = 0;
    if (*s && cap > 4) { out[cap - 4] = '.'; out[cap - 3] = '.'; out[cap - 2] = '.'; out[cap - 1] = 0; }
}

/* ---- pixels ---- */

static int region_colors(ExQa *q, uint64_t id, const uint8_t *want, int *distinct, int *has_want) {
    ExA11yInfo in;
    ExWidget *root = q->h.root ? q->h.root(q->h.user) : NULL;
    int w = 0, h = 0, x0, y0, x1, y1, x, y;
    uint8_t *px;
    uint8_t first[3] = {0, 0, 0};
    float scale;
    *distinct = 0; *has_want = 0;
    if (!q->h.pixels || !root) return fail(q, "this program cannot read its pixels");
    if (ex_a11y_get(q->tree, id, &in) != 0) return fail(q, "the widget is gone");
    if (in.w < 1 || in.h < 1) return fail(q, "the widget has no size on screen");
    px = q->h.pixels(q->h.user, &w, &h);
    if (!px) return fail(q, "the frame could not be read");
    scale = root->w > 0 ? (float)w / root->w : 1.0f;
    x0 = (int)(in.x * scale); y0 = (int)(in.y * scale); x1 = (int)((in.x + in.w) * scale); y1 = (int)((in.y + in.h) * scale);
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > w) x1 = w;
    if (y1 > h) y1 = h;
    for (y = y0; y < y1; y++)
        for (x = x0; x < x1; x++) {
            const uint8_t *p = px + ((size_t)y * (size_t)w + (size_t)x) * 3;
            if (*distinct == 0) { memcpy(first, p, 3); *distinct = 1; }
            else if (*distinct == 1 && (abs(p[0] - first[0]) > 4 || abs(p[1] - first[1]) > 4 || abs(p[2] - first[2]) > 4)) *distinct = 2;
            if (want && abs(p[0] - want[0]) <= 10 && abs(p[1] - want[1]) <= 10 && abs(p[2] - want[2]) <= 10) *has_want = 1;
        }
    free(px);
    return EX_QA_DONE;
}

/* ---- the dump ---- */

typedef struct Buf { char *s; size_t n, cap; } Buf;
static void bput(Buf *b, const char *fmt, ...) {
    va_list ap;
    int k;
    if (b->cap - b->n < 2048) {
        size_t nc = b->cap ? b->cap * 2 : 8192;
        char *ns = realloc(b->s, nc);
        if (!ns) return;
        b->s = ns; b->cap = nc;
    }
    va_start(ap, fmt);
    k = vsnprintf(b->s + b->n, b->cap - b->n, fmt, ap);
    va_end(ap);
    if (k > 0) b->n += (size_t)k < b->cap - b->n ? (size_t)k : b->cap - b->n - 1;
}

static void dump_node(ExQa *q, Buf *b, uint64_t id, int depth) {
    ExA11yInfo in;
    size_t i;
    char name[200], value[200];
    if (ex_a11y_get(q->tree, id, &in) != 0) return;
    shorten(in.name ? in.name : "", name, sizeof name);
    bput(b, "%*s%s \"%s\"", depth * 2, "", ex_a11y_role_name(in.role), name);
    if (in.w > 0 && in.h > 0) bput(b, " @%d,%d %dx%d", (int)in.x, (int)in.y, (int)in.w, (int)in.h);
    if (id == ex_a11y_focus(q->tree)) bput(b, " [focused]");
    if (in.value && in.value[0]) { shorten(in.value, value, 120); bput(b, " = \"%s\"", value); }
    bput(b, "\n");
    for (i = 0; i < in.child_count; i++) dump_node(q, b, ex_a11y_child(q->tree, id, i), depth + 1);
}

char *ex_qa_dump(ExQa *q) {
    Buf b = {0};
    sync_tree(q);
    bput(&b, "");
    if (ex_a11y_root(q->tree)) dump_node(q, &b, ex_a11y_root(q->tree), 0);
    return b.s;
}

/* ---- commands ---- */

/* The centre of a node: 1, 0 when it has no box, -1 when the centre is outside the window or outside a box above it (scrolled out of a list or a page). */
static int center_of(ExQa *q, uint64_t id, float *x, float *y) {
    ExA11yInfo in, p;
    ExWidget *root = q->h.root ? q->h.root(q->h.user) : NULL;
    uint64_t up;
    if (ex_a11y_get(q->tree, id, &in) != 0 || in.w < 1 || in.h < 1) return 0;
    *x = in.x + in.w / 2; *y = in.y + in.h / 2;
    if (root && (*x < 0 || *y < 0 || *x >= root->w || *y >= root->h)) return -1;
    for (up = in.parent; up && ex_a11y_get(q->tree, up, &p) == 0; up = p.parent)
        if (p.w >= 1 && p.h >= 1 && (*x < p.x || *y < p.y || *x >= p.x + p.w || *y >= p.y + p.h)) return -1;
    return 1;
}

static ExWidget *widget_with_id(ExWidget *w, uint64_t id) {
    ExWidget *c;
    for (; w; w = w->next) {
        if (w->id == id) return w;
        if ((c = widget_with_id(w->first_child, id)) != NULL) return c;
    }
    return NULL;
}

/* Scrolls the box above a widget so it shows, as a person would before clicking it. 1 if there was a widget to scroll to. */
static int scroll_to(ExQa *q, uint64_t id) {
    ExUi *ui = q->h.ui ? q->h.ui(q->h.user) : NULL;
    ExWidget *root = q->h.root ? q->h.root(q->h.user) : NULL, *ov = q->h.overlay ? q->h.overlay(q->h.user) : NULL, *w;
    if (!ui || !root) return 0;
    w = widget_with_id(root, id);
    if (!w && ov) w = widget_with_id(ov, id);
    if (!w) return 0;
    ex_ui_scroll_into_view(ui, w);          /* it scrolls by the positions of the last layout: the next try waits for a frame */
    ex_ui_request_frame();
    return 1;
}

/* One check (no waiting): EX_QA_DONE when it holds, EX_QA_FAIL with a message when not, EX_QA_UNKNOWN for a word that is not a check. */
static int check(ExQa *q, const char *line) {
    char a[QA_MAX_ARGS][700], text[4096], desc[300];
    int n = split_args(line, a, QA_MAX_ARGS), count = 0;
    uint64_t id;
    if (n < 1) return EX_QA_UNKNOWN;
    if (!strcmp(a[0], "expect") && n >= 2) {
        id = find(q, a[1], &count);
        return id ? EX_QA_DONE : not_found(q, a[1]);
    }
    if ((!strcmp(a[0], "expect-onscreen") || !strcmp(a[0], "expect-offscreen")) && n >= 2) {   /* inside the window and every box above it (not scrolled away), or not */
        float x, y;
        int on;
        id = find(q, a[1], &count);
        if (!id) return not_found(q, a[1]);
        on = center_of(q, id, &x, &y) > 0;
        if (on == (a[0][7] == 'o' && a[0][8] == 'n')) return EX_QA_DONE;
        describe(q, id, desc, sizeof desc);
        return fail(q, "%s is %s (%s)", a[1], on ? "on screen" : "not on screen", desc);
    }
    if (!strcmp(a[0], "expect-not") && n >= 2) {
        id = find(q, a[1], &count);
        if (!id) return EX_QA_DONE;
        describe(q, id, desc, sizeof desc);
        return fail(q, "%s is shown (%s) and should not be", a[1], desc);
    }
    if (!strcmp(a[0], "expect-count") && n >= 3) {
        find(q, a[1], &count);
        return count == atoi(a[2]) ? EX_QA_DONE : fail(q, "%d widgets match %s, not %s", count, a[1], a[2]);
    }
    if (!strcmp(a[0], "expect-focus") && n >= 2) {
        uint64_t f, t;
        find(q, "focus", &count);
        f = ex_a11y_focus(q->tree);
        t = find(q, a[1], &count);
        if (t && t == f) return EX_QA_DONE;
        describe(q, f, desc, sizeof desc);
        return t ? fail(q, "the focus is on %s, not on %s", desc, a[1]) : not_found(q, a[1]);
    }
    if ((!strcmp(a[0], "expect-value") || !strcmp(a[0], "expect-value-has") || !strcmp(a[0], "expect-value-lacks")) && n >= 3) {
        ExA11yInfo in;
        char got[400];
        id = find(q, a[1], &count);
        if (!id) return not_found(q, a[1]);
        rest_text(line, 2, text, sizeof text);
        ex_a11y_get(q->tree, id, &in);
        shorten(in.value ? in.value : "", got, sizeof got);
        if (!strcmp(a[0], "expect-value")) return in.value && !strcmp(in.value, text) ? EX_QA_DONE : fail(q, "%s holds \"%s\"", a[1], got);
        if (!strcmp(a[0], "expect-value-has")) return in.value && strstr(in.value, text) ? EX_QA_DONE : fail(q, "%s does not contain the text; it holds \"%s\"", a[1], got);
        return !in.value || !strstr(in.value, text) ? EX_QA_DONE : fail(q, "%s contains the text and should not; it holds \"%s\"", a[1], got);
    }
    if (!strcmp(a[0], "expect-url-opened") && n >= 2) {   /* expect-url-opened URL [N]: the address was handed to the browser at least N times (EXHAUST_URL_LOG) */
        const char *log = getenv("EXHAUST_URL_LOG");
        size_t len = 0;
        char *t = log ? ex_platform_read_file(log, &len) : NULL, *p;
        int want = n >= 3 ? atoi(a[2]) : 1, got = 0;
        size_t ul = strlen(a[1]);
        for (p = t; p && *p; ) {
            char *e = strchr(p, '\n');
            size_t l = e ? (size_t)(e - p) : strlen(p);
            if (l == ul && !memcmp(p, a[1], ul)) got++;
            p = e ? e + 1 : p + l;
        }
        free(t);
        if (!log) return fail(q, "EXHAUST_URL_LOG is not set: run the scenario with qa_run");
        if (got < (want > 0 ? want : 1)) return fail(q, "%s was opened %d time(s), not %d", a[1], got, want > 0 ? want : 1);
        return EX_QA_DONE;
    }
    if ((!strcmp(a[0], "expect-view") || !strcmp(a[0], "expect-mode") || !strcmp(a[0], "expect-path")) && n >= 2) {
        const char *view = NULL, *mode = NULL, *path = NULL, *got;
        if (!q->h.tab) return fail(q, "this program cannot tell the active tab");
        q->h.tab(q->h.user, &view, &mode, &path);
        got = a[0][7] == 'v' ? view : a[0][7] == 'm' ? mode : path;
        rest_text(line, 1, text, sizeof text);
        return got && !strcmp(got, text) ? EX_QA_DONE : fail(q, "the active tab's %s is \"%s\", not \"%s\"", a[0] + 7, got ? got : "(no tab)", text);
    }
    if (!strcmp(a[0], "expect-file") && n >= 2) return vault_file_exists(q, a[1]) ? EX_QA_DONE : fail(q, "the file %s is not in the vault", a[1]);
    if (!strcmp(a[0], "expect-no-file") && n >= 2) return !vault_file_exists(q, a[1]) ? EX_QA_DONE : fail(q, "the file %s is in the vault and should not be", a[1]);
    if ((!strcmp(a[0], "expect-file-has") || !strcmp(a[0], "expect-file-lacks") || !strcmp(a[0], "expect-file-is")) && n >= 3) {
        size_t len = 0;
        char *data = read_vault_file(q, a[1], &len);
        char got[400];
        int ok;
        if (!data) return fail(q, "the file %s cannot be read", a[1]);
        rest_text(line, 2, text, sizeof text);
        ok = !strcmp(a[0], "expect-file-has") ? strstr(data, text) != NULL : !strcmp(a[0], "expect-file-lacks") ? strstr(data, text) == NULL : strcmp(data, text) == 0;
        shorten(data, got, sizeof got);
        free(data);
        return ok ? EX_QA_DONE : fail(q, "%s: the file holds \"%s\"", a[1], got);
    }
    if ((!strcmp(a[0], "expect-drawn") || !strcmp(a[0], "expect-color") || !strcmp(a[0], "expect-no-color")) && n >= 2) {
        uint8_t want[3];
        int distinct, has, r;
        id = find(q, a[1], &count);
        if (!id) return not_found(q, a[1]);
        if (a[0][7] != 'd') {
            if (n < 3) return EX_QA_UNKNOWN;
            if (!q->h.color || !q->h.color(q->h.user, a[2], want)) return fail(q, "no colour token named %s", a[2]);
        }
        r = region_colors(q, id, a[0][7] == 'd' ? NULL : want, &distinct, &has);
        if (r != EX_QA_DONE) return r;
        if (a[0][7] == 'd') return distinct >= 2 ? EX_QA_DONE : fail(q, "%s is drawn in one flat colour: nothing is shown in it", a[1]);
        if (!strcmp(a[0], "expect-color")) return has ? EX_QA_DONE : fail(q, "%s has no pixel of the colour %s", a[1], a[2]);
        return !has ? EX_QA_DONE : fail(q, "%s has pixels of the colour %s and should not", a[1], a[2]);
    }
    if (!strcmp(a[0], "expect-max-frame") && n >= 2) {
        double ms;
        if (!q->h.max_frame_ms) return fail(q, "this program does not time its frames");
        ms = q->h.max_frame_ms(q->h.user, 0);
        return ms <= atof(a[1]) ? EX_QA_DONE : fail(q, "the slowest frame took %.1f ms (the limit is %s ms)", ms, a[1]);
    }
    return EX_QA_UNKNOWN;
}

static void new_state(ExQa *q, int line_no, uint64_t now) {
    if (q->state_line != line_no) { q->state_line = line_no; q->state_start = now; q->phase = 0; }
}

static void end_state(ExQa *q) { q->state_line = -1; q->phase = 0; }

/* A click by the mouse at the centre of a widget, in steps a frame apart: move, press, release (and again for a double click). */
static int click_step(ExQa *q, const char *verb, const char *target, int line_no, uint64_t now, uint64_t *next) {
    int count = 0, kind = !strcmp(verb, "rclick") ? 1 : !strcmp(verb, "dclick") ? 2 : !strcmp(verb, "hover") ? 3 : 0;
    new_state(q, line_no, now);
    if (q->phase == 0) {
        float x, y;
        int c;
        uint64_t id = find(q, target, &count);
        if (!id) { end_state(q); return not_found(q, target); }
        c = center_of(q, id, &x, &y);
        if (c == 0) {   /* a row of a list or of the file tree has no box of its own: it is pressed as Enter on it would */
            ExUi *ui = q->h.ui ? q->h.ui(q->h.user) : NULL;
            ExWidget *root = q->h.root ? q->h.root(q->h.user) : NULL;
            end_state(q);
            if (kind == 0 && ui && root && ex_ui_a11y_action_with(ui, root, q->h.overlay ? q->h.overlay(q->h.user) : NULL, id, EX_A11Y_ACTION_CLICK) == 0) return EX_QA_DONE;
            return fail(q, "%s has no box on screen to %s", target, verb);
        }
        if (c < 0 && q->scrolls < 5 && scroll_to(q, id)) { q->scrolls++; *next = now + 120; return EX_QA_AGAIN; }   /* scrolled out: scroll to it, and look again next frame */
        q->scrolls = 0;
        if (c < 0) { end_state(q); return fail(q, "%s is not on screen (at %.0f, %.0f: outside the window or scrolled out of its box)", target, x, y); }
        if (!q->h.mouse) { end_state(q); return fail(q, "this program cannot take scripted mouse input"); }
        q->px = x; q->py = y; q->node = id;
        q->h.mouse(q->h.user, EX_QA_MOUSE_MOVE, x, y, 0);
        q->phase = 1;
        *next = now + 30;
        return kind == 3 ? (end_state(q), EX_QA_DONE) : EX_QA_AGAIN;
    }
    if (q->phase == 1) { q->h.mouse(q->h.user, kind == 1 ? EX_QA_MOUSE_RDOWN : EX_QA_MOUSE_DOWN, q->px, q->py, 1); q->phase = 2; *next = now + 30; return EX_QA_AGAIN; }
    if (q->phase == 2) {
        q->h.mouse(q->h.user, kind == 1 ? EX_QA_MOUSE_RUP : EX_QA_MOUSE_UP, q->px, q->py, 1);
        if (kind == 2) { q->phase = 3; *next = now + 30; return EX_QA_AGAIN; }
        end_state(q); *next = now + 50; return EX_QA_DONE;
    }
    if (q->phase == 3) { q->h.mouse(q->h.user, EX_QA_MOUSE_DOWN, q->px, q->py, 2); q->phase = 4; *next = now + 30; return EX_QA_AGAIN; }
    q->h.mouse(q->h.user, EX_QA_MOUSE_UP, q->px, q->py, 2);
    end_state(q); *next = now + 50;
    return EX_QA_DONE;
}

int ex_qa_step(ExQa *q, const char *line, int line_no, uint64_t now, uint64_t *next) {
    char a[QA_MAX_ARGS][700], text[4096];
    int n, r;
    *next = now;
    while (*line == ' ' || *line == '\t') line++;
    if (!*line || *line == '#' || *line == '\r') return EX_QA_DONE;          /* blank lines and comments */
    n = split_args(line, a, QA_MAX_ARGS);
    if (n < 1) return EX_QA_DONE;
    if (!strcmp(a[0], "click") || !strcmp(a[0], "rclick") || !strcmp(a[0], "dclick") || !strcmp(a[0], "hover")) {
        if (n < 2) return fail(q, "%s needs a target", a[0]);
        return click_step(q, a[0], a[1], line_no, now, next);
    }
    if ((!strcmp(a[0], "click-item") || !strcmp(a[0], "rclick-item") || !strcmp(a[0], "dclick-item") || !strcmp(a[0], "hover-item")) && n >= 3) {
        /* click-item TARGET NAME: on a thing a view draws that has no widget of its own (a node of the graph, a card of a canvas), found by its name */
        new_state(q, line_no, now);
        if (q->phase == 0) {
            int count = 0;
            uint64_t id = find(q, a[1], &count);
            ExA11yInfo in;
            float x, y;
            if (!id) { end_state(q); return not_found(q, a[1]); }
            ex_a11y_get(q->tree, id, &in);
            if (!q->h.item_point || !q->h.item_point(q->h.user, id, a[2], &x, &y)) { end_state(q); return fail(q, "%s draws nothing named \"%s\" on screen", a[1], a[2]); }
            if (x < in.x || y < in.y || x >= in.x + in.w || y >= in.y + in.h) { end_state(q); return fail(q, "\"%s\" is outside %s (at %.0f, %.0f)", a[2], a[1], x, y); }
            q->px = x; q->py = y; q->node = id;
            q->h.mouse(q->h.user, EX_QA_MOUSE_MOVE, x, y, 0);
            if (a[0][0] == 'h') { end_state(q); *next = now + 30; return EX_QA_DONE; }      /* hover-item, hover-text: the pointer stays there */
            q->phase = 1; *next = now + 30;
            return EX_QA_AGAIN;
        }
        {
            const char *verb = a[0][0] == 'r' ? "rclick" : a[0][0] == 'd' ? "dclick" : a[0][0] == 'h' ? "hover" : "click";
            return click_step(q, verb, a[1], line_no, now, next);
        }
    }
    if ((!strcmp(a[0], "click-text") || !strcmp(a[0], "rclick-text") || !strcmp(a[0], "dclick-text") || !strcmp(a[0], "hover-text")) && n >= 3) {   /* click-text TARGET TEXT [N]: on the N-th place the text shows in a note */
        new_state(q, line_no, now);
        if (q->phase == 0) {
            int count = 0, nth = n >= 4 ? atoi(a[3]) : 1, i;
            uint64_t id = find(q, a[1], &count);
            ExA11yInfo in;
            const char *hit = NULL;
            float x, y;
            ExWidget *root = q->h.root ? q->h.root(q->h.user) : NULL;
            if (!id) { end_state(q); return not_found(q, a[1]); }
            ex_a11y_get(q->tree, id, &in);
            if (q->h.text_named && q->h.text_named(q->h.user, id, a[2], nth, &x, &y)) goto at_point;   /* a reading view: by the text it draws */
            for (i = 0, hit = in.value; hit && i < (nth > 0 ? nth : 1); i++) { hit = strstr(i ? hit + 1 : hit, a[2]); }
            if (!hit) { end_state(q); return fail(q, "%s does not show the text \"%s\"%s", a[1], a[2], nth > 1 ? " that many times" : ""); }
            if (!q->h.text_point || !q->h.text_point(q->h.user, id, (size_t)(hit - in.value) + strlen(a[2]) / 2, &x, &y)) { end_state(q); return fail(q, "%s is not a note's text that can be clicked by its text", a[1]); }
        at_point:
            if ((root && (x < 0 || y < 0 || x >= root->w || y >= root->h)) || x < in.x || y < in.y || x >= in.x + in.w || y >= in.y + in.h) { end_state(q); return fail(q, "the text \"%s\" is not on screen (at %.0f, %.0f)", a[2], x, y); }
            q->px = x; q->py = y; q->node = id;
            q->h.mouse(q->h.user, EX_QA_MOUSE_MOVE, x, y, 0);
            if (a[0][0] == 'h') { end_state(q); *next = now + 30; return EX_QA_DONE; }      /* hover-item, hover-text: the pointer stays there */
            q->phase = 1; *next = now + 30;
            return EX_QA_AGAIN;
        }
        {   /* the rest of the click is the same as for a widget */
            const char *verb = a[0][0] == 'r' ? "rclick" : a[0][0] == 'd' ? "dclick" : a[0][0] == 'h' ? "hover" : "click";
            return click_step(q, verb, a[1], line_no, now, next);
        }
    }
    if (!strcmp(a[0], "wheel") && n >= 3 && strchr("-+0123456789", a[2][0]) && a[1][0] && !strchr("0123456789", a[1][0])) {
        /* wheel TARGET DY: the pointer to the middle of the target, then DY notches of the wheel (below 0 scrolls down) */
        int count = 0, c;
        float x, y;
        uint64_t id = find(q, a[1], &count);
        if (!id) return not_found(q, a[1]);
        c = center_of(q, id, &x, &y);
        if (c <= 0) return fail(q, "%s is not on screen to turn the wheel over", a[1]);
        q->h.mouse(q->h.user, EX_QA_MOUSE_MOVE, x, y, 0);
        q->h.mouse(q->h.user, EX_QA_MOUSE_WHEEL, x, y, atoi(a[2]));
        *next = now + 150;
        return EX_QA_DONE;
    }
    if ((!strcmp(a[0], "press") || !strcmp(a[0], "focus-on")) && n >= 2) {   /* the screen reader's way: press a button or row, or move the focus */
        int count = 0;
        uint64_t id = find(q, a[1], &count);
        ExUi *ui = q->h.ui ? q->h.ui(q->h.user) : NULL;
        ExWidget *root = q->h.root ? q->h.root(q->h.user) : NULL;
        if (!id) return not_found(q, a[1]);
        if (!ui || !root || ex_ui_a11y_action_with(ui, root, q->h.overlay ? q->h.overlay(q->h.user) : NULL, id, a[0][0] == 'p' ? EX_A11Y_ACTION_CLICK : EX_A11Y_ACTION_FOCUS) != 0) return fail(q, "%s cannot be %s", a[1], a[0][0] == 'p' ? "pressed" : "focused");
        *next = now + 50;
        return EX_QA_DONE;
    }
    if (!strcmp(a[0], "type")) {   /* one text event for each character, as a keyboard sends them */
        const unsigned char *p;
        rest_text(line, 1, text, sizeof text);
        if (!q->h.text) return fail(q, "this program cannot take scripted text");
        for (p = (const unsigned char *)text; *p;) {
            size_t len = *p < 0x80 ? 1 : (*p >> 5) == 6 ? 2 : (*p >> 4) == 14 ? 3 : 4, i;
            char *slot = q->typed[q->ntyped++ % 1024];
            for (i = 0; i < len && p[i]; i++) slot[i] = (char)p[i];
            slot[i] = 0;
            p += i;
            q->h.text(q->h.user, slot);
        }
        *next = now + 50;
        return EX_QA_DONE;
    }
    if (!strcmp(a[0], "command") && n >= 2) {
        int rc;
        if (!q->h.command) return fail(q, "this program cannot run commands from a script");
        rc = q->h.command(q->h.user, a[1]);
        *next = now + 50;
        return rc == 0 ? EX_QA_DONE : fail(q, "the command %s %s", a[1], rc == -1 ? "does not exist" : rc == -2 ? "is not bound to anything" : "is not available now");
    }
    if ((!strcmp(a[0], "wait-for") || !strcmp(a[0], "wait-gone")) && n >= 2) {
        int count = 0, ms = n >= 3 ? atoi(a[2]) : 5000;
        uint64_t id;
        new_state(q, line_no, now);
        id = find(q, a[1], &count);
        if ((id != 0) == (a[0][5] == 'f')) { end_state(q); q->checks++; return EX_QA_DONE; }
        if (now - q->state_start < (uint64_t)ms) { *next = now + 50; return EX_QA_AGAIN; }
        end_state(q);
        if (a[0][5] == 'f') { r = not_found(q, a[1]); { char m[1600]; snprintf(m, sizeof m, "after %d ms, %.1500s", ms, q->err); snprintf(q->err, sizeof q->err, "%s", m); } return r; }
        return fail(q, "%s is still shown after %d ms", a[1], ms);
    }
    if (!strcmp(a[0], "within") && n >= 3) {   /* within MS CHECK: the check is tried until it holds or the time is up */
        int ms = atoi(a[1]);
        const char *inner = line;
        while (*inner == ' ') inner++;
        inner += 6;
        while (*inner == ' ') inner++;
        while (*inner && *inner != ' ') inner++;
        new_state(q, line_no, now);
        r = check(q, inner);
        if (r == EX_QA_UNKNOWN) { end_state(q); return fail(q, "within: %s is not a check", inner); }
        if (r == EX_QA_DONE) { end_state(q); q->checks++; return EX_QA_DONE; }
        if (now - q->state_start < (uint64_t)ms) { *next = now + 50; return EX_QA_AGAIN; }
        end_state(q);
        { char m[1600]; snprintf(m, sizeof m, "after %d ms, %.1500s", ms, q->err); snprintf(q->err, sizeof q->err, "%s", m); }
        return EX_QA_FAIL;
    }
    if (!strcmp(a[0], "reset-frames")) { if (q->h.max_frame_ms) q->h.max_frame_ms(q->h.user, 1); return EX_QA_DONE; }
    if (!strcmp(a[0], "dump")) {
        char *d = ex_qa_dump(q);
        if (n >= 2) { FILE *f = fopen(a[1], "wb"); if (f) { if (d) fputs(d, f); fclose(f); } }
        else fprintf(stderr, "%s", d ? d : "");
        free(d);
        return EX_QA_DONE;
    }
    if (!strcmp(a[0], "log")) { rest_text(line, 1, text, sizeof text); fprintf(stderr, "QA log: %s\n", text); return EX_QA_DONE; }
    r = check(q, line);
    if (r == EX_QA_DONE) q->checks++;
    return r;
}
