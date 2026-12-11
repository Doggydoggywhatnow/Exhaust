/* mermaid_basic (6d-ii) and mermaid_more (6d-iii): Mermaid diagrams are parsed and laid out into shapes, lines and texts. mermaid_basic: flowcharts and
 * sequence diagrams; mermaid_more: class, state, entity-relationship, pie and gantt diagrams. Common to both: The sample diagrams in
 * tests/data/mermaid match their golden listings (`<name>.golden`, the "render output": one item a line, numbers to two decimals, compared with a
 * tolerance of 0.03 so a platform's floating point rounding cannot fail it); the layout follows the rules by position (no overlapping nodes, edges that
 * start and end on nodes, ranks in the direction asked for, subgraph boxes around their members, sequence messages in order between their lifelines,
 * frames around their messages, activation bars); bad input is reported and draws nothing; the reading view draws a diagram and shows a bad one as source.
 * Usage: test_mermaid DATA_DIR [--more] [--update]   (--more: the types of 6d-iii; --update writes the golden files)  |  test_mermaid --dump FILE | --ppm FILE OUT.ppm */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "exhaust_diagram.h"
#include "exhaust_diagramdraw.h"
#include "exhaust_platform.h"
#include "exhaust_theme.h"
#include "reading_view.h"

static int failures;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

static ExFont *g_font;
static const char *g_dir = ".";

static ExDiagram *parse(const char *src) { return ex_diagram_parse(g_font, src, strlen(src)); }
static ExDiagram *parse_file(const char *name) {
    char path[600];
    size_t len = 0;
    char *src;
    ExDiagram *d;
    snprintf(path, sizeof path, "%s/%s.mmd", g_dir, name);
    src = ex_platform_read_file(path, &len);
    if (!src) { fprintf(stderr, "cannot read %s\n", path); failures++; return NULL; }
    d = ex_diagram_parse(g_font, src, len);
    free(src);
    return d;
}

/* ---- goldens ---- */
static int same_token(const char *a, size_t la, const char *b, size_t lb) {
    char x[64], y[64], *ex, *ey;
    double u, v;
    if (la == lb && !memcmp(a, b, la)) return 1;
    if (la >= sizeof x || lb >= sizeof y) return 0;
    memcpy(x, a, la); x[la] = 0; memcpy(y, b, lb); y[lb] = 0;
    u = strtod(x, &ex); v = strtod(y, &ey);
    return *ex == 0 && *ey == 0 && la && lb && fabs(u - v) <= 0.031;
}
static int sep(char c) { return c == ' ' || c == ',' || c == ':' || c == '\n' || c == '=' || c == 0; }
/* returns 0 when the listings agree token by token (numbers within 0.03), else the 1-based line of the first difference */
static int compare_listings(const char *a, const char *b) {
    int line = 1;
    for (;;) {
        size_t la = 0, lb = 0;
        while (*a == ' ' || *a == ',' || *a == ':' || *a == '=') a++;
        while (*b == ' ' || *b == ',' || *b == ':' || *b == '=') b++;
        if (*a == '\n' || !*a || *b == '\n' || !*b) {
            if ((*a == '\n' || !*a) != (*b == '\n' || !*b)) return line;
            if (!*a && !*b) return 0;
            a += *a == '\n'; b += *b == '\n'; line++;
            if (!*a && !*b) return 0;
            continue;
        }
        if (*a == '"') { /* a quoted text is compared whole */
            const char *ea = strchr(a + 1, '"'), *eb = strchr(b + 1, '"');
            if (!ea || !eb || *b != '"' || ea - a != eb - b || memcmp(a, b, (size_t)(ea - a))) return line;
            a = ea + 1; b = eb + 1;
            continue;
        }
        while (!sep(a[la])) la++;
        while (!sep(b[lb])) lb++;
        if (!same_token(a, la, b, lb)) return line;
        a += la; b += lb;
    }
}

static int update_goldens;
static void test_golden(const char *name) {
    char path[600], *buf = malloc(1 << 20), *want;
    ExDiagram *d = parse_file(name);
    size_t len = 0;
    int diff;
    if (!d || !buf) { free(buf); ex_diagram_free(d); return; }
    CHECK(!ex_diagram_error(d));
    ex_diagram_dump(d, buf, 1 << 20);
    snprintf(path, sizeof path, "%s/%s.golden", g_dir, name);
    if (update_goldens) { FILE *f = fopen(path, "wb"); if (f) { fputs(buf, f); fclose(f); } }
    want = ex_platform_read_file(path, &len);
    CHECK(want != NULL);
    if (want) {
        diff = compare_listings(buf, want);
        if (diff) fprintf(stderr, "%s: the listing differs from %s at line %d\n", name, path, diff);
        CHECK(diff == 0);
        free(want);
    }
    free(buf);
    ex_diagram_free(d);
}

/* ---- helpers over the items ---- */
typedef struct View { const ExDiagram *d; const ExDItem *it; size_t n; const float *pts; } View;
static View view(const ExDiagram *d) { View v; v.d = d; v.it = ex_diagram_items(d, &v.n); v.pts = ex_diagram_points(d, NULL); return v; }
static int is_shape(const ExDItem *it) { return it->kind <= EXD_DOUBLE_CIRCLE; }
static const ExDItem *find_text(const View *v, const char *text) {
    size_t i;
    for (i = 0; i < v->n; i++) if (v->it[i].kind == EXD_TEXT && !strcmp(ex_diagram_text(v->d, &v->it[i]), text)) return &v->it[i];
    return NULL;
}
static int count_texts(const View *v, const char *text) {
    size_t i; int c = 0;
    for (i = 0; i < v->n; i++) if (v->it[i].kind == EXD_TEXT && !strcmp(ex_diagram_text(v->d, &v->it[i]), text)) c++;
    return c;
}
static int count_kind(const View *v, int kind) { size_t i; int c = 0; for (i = 0; i < v->n; i++) if (v->it[i].kind == kind) c++; return c; }
/* the box (a node, not a panel or a label background) whose text is `text` */
static const ExDItem *node_box(const View *v, const char *text) {
    const ExDItem *t = find_text(v, text);
    size_t i;
    if (!t) return NULL;
    for (i = 0; i < v->n; i++) {
        const ExDItem *b = &v->it[i];
        if (is_shape(b) && b->fill == EXD_C_NODE_FILL && t->x >= b->x - 0.01f && t->x <= b->x + b->w + 0.01f && t->y >= b->y - 0.01f && t->y <= b->y + b->h + 0.01f) return b;
    }
    return NULL;
}
static float cx(const ExDItem *b) { return b->x + b->w / 2.0f; }
static float cy(const ExDItem *b) { return b->y + b->h / 2.0f; }
static int inside(const ExDItem *b, float x, float y, float tol) { return x >= b->x - tol && x <= b->x + b->w + tol && y >= b->y - tol && y <= b->y + b->h + tol; }

static void check_nodes(const char *name, int any_shape);
static void test_no_overlap_and_endpoints(const char *name) { check_nodes(name, 0); }
/* any_shape: a link may also end on a panel (a composite state), a start dot or a note */
static void check_nodes(const char *name, int any_shape) {
    ExDiagram *d = parse_file(name);
    View v;
    size_t i, j;
    if (!d) return;
    v = view(d);
    for (i = 0; i < v.n; i++) {
        if (!is_shape(&v.it[i]) || v.it[i].fill != EXD_C_NODE_FILL) continue;
        for (j = i + 1; j < v.n; j++) {
            const ExDItem *a = &v.it[i], *b = &v.it[j];
            if (!is_shape(b) || b->fill != EXD_C_NODE_FILL) continue;
            if (!(a->x + a->w <= b->x + 0.01f || b->x + b->w <= a->x + 0.01f || a->y + a->h <= b->y + 0.01f || b->y + b->h <= a->y + 0.01f)) {
                fprintf(stderr, "%s: two nodes overlap\n", name);
                failures++;
            }
        }
    }
    for (i = 0; i < v.n; i++) {   /* every link starts and ends on a node */
        const ExDItem *l = &v.it[i];
        size_t k;
        int ok_start = 0, ok_end = 0;
        if (l->kind != EXD_LINE) continue;
        for (k = 0; k < v.n; k++) {
            if (!is_shape(&v.it[k]) || (any_shape ? v.it[k].fill == EXD_C_LABEL_BG || v.it[k].fill == EXD_C_NONE : v.it[k].fill != EXD_C_NODE_FILL)) continue;
            if (inside(&v.it[k], v.pts[l->pt0], v.pts[l->pt0 + 1], 0.06f)) ok_start = 1;
            if (inside(&v.it[k], v.pts[l->pt0 + 2 * (l->npt - 1)], v.pts[l->pt0 + 2 * (l->npt - 1) + 1], 0.06f)) ok_end = 1;
        }
        if (!ok_start || !ok_end) fprintf(stderr, "%s: a link has an end that is on no node\n", name);
        CHECK(ok_start && ok_end);
    }
    ex_diagram_free(d);
}

static void test_flowcharts(void) {
    ExDiagram *d;
    View v;
    const ExDItem *a, *b, *c, *e;
    size_t i;
    int heads = 0;
    test_no_overlap_and_endpoints("flow1"); test_no_overlap_and_endpoints("flow2"); test_no_overlap_and_endpoints("flow3"); test_no_overlap_and_endpoints("flow4");

    d = parse_file("flow1");                              /* top to down */
    v = view(d);
    CHECK(ex_diagram_kind(d) == EXD_FLOWCHART);
    a = node_box(&v, "Start"); b = node_box(&v, "Is it working?"); c = node_box(&v, "Great"); e = node_box(&v, "Done");
    CHECK(a && b && c && e);
    if (a && b && c && e) {
        CHECK(cy(a) < cy(b) && cy(b) < cy(c) && cy(c) < cy(e));
        CHECK(fabsf(cx(a) - cx(b)) < 0.5f);                /* the first two are in one column */
        CHECK(b->kind == EXD_DIAMOND && e->kind == EXD_ELLIPSE && e->w == e->h);
        CHECK(node_box(&v, "Debug") != NULL && cx(node_box(&v, "Debug")) > cx(c));
    }
    CHECK(count_kind(&v, EXD_LINE) == 5);
    for (i = 0; i < v.n; i++) if (v.it[i].kind == EXD_LINE && v.it[i].head_end == EXD_H_ARROW) heads++;
    CHECK(heads == 5);
    {   /* the loop D --> B goes back up: its last point is above its first */
        int up = 0;
        for (i = 0; i < v.n; i++) if (v.it[i].kind == EXD_LINE && v.pts[v.it[i].pt0 + 2 * (v.it[i].npt - 1) + 1] < v.pts[v.it[i].pt0 + 1] - 0.5f) up++;
        CHECK(up == 1);
    }
    CHECK(find_text(&v, "Yes") && find_text(&v, "No"));                         /* link labels, on a background that hides the line */
    CHECK(find_text(&v, "Yes")->stroke == EXD_C_MUTED && find_text(&v, "Yes")->size < 1.0f);
    ex_diagram_free(d);

    d = parse_file("flow2");                              /* left to right, a subgraph, shapes, link styles */
    v = view(d);
    a = node_box(&v, "Browser"); b = node_box(&v, "Gateway"); c = node_box(&v, "Database");
    CHECK(a && b && c);
    if (a && b && c) CHECK(cx(a) < cx(b) && cx(b) < cx(c));
    CHECK(b && b->kind == EXD_SUBROUTINE && c && c->kind == EXD_CYLINDER && node_box(&v, "Queue") && node_box(&v, "Queue")->kind == EXD_FLAG);
    CHECK(node_box(&v, "Worker") && node_box(&v, "Worker")->kind == EXD_HEXAGON);
    CHECK(count_kind(&v, EXD_LINE) == 8);                                      /* A & B --> C makes two */
    {
        int dashed = 0, thick = 0, circle = 0;
        for (i = 0; i < v.n; i++) if (v.it[i].kind == EXD_LINE) { dashed += v.it[i].dash == 1; thick += v.it[i].width > 0.15f; circle += v.it[i].head_end == EXD_H_CIRCLE; }
        CHECK(dashed == 1 && thick == 1 && circle == 1);
    }
    {   /* the subgraph box holds its two nodes and nothing else of the nodes; its title is bold */
        const ExDItem *panel = NULL, *title = find_text(&v, "Front end");
        for (i = 0; i < v.n; i++) if (is_shape(&v.it[i]) && v.it[i].fill == EXD_C_PANEL) panel = &v.it[i];
        CHECK(panel && title && title->bold);
        if (panel && a && b) CHECK(inside(panel, a->x, a->y, 0.01f) && inside(panel, b->x + b->w, b->y + b->h, 0.01f));
        if (panel && c) CHECK(!(inside(panel, c->x, c->y, 0.0f)));
    }
    CHECK(find_text(&v, "text on a line") != NULL);
    ex_diagram_free(d);

    d = parse_file("flow3");                              /* right to left, line breaks, a loop, an invisible link */
    v = view(d);
    a = node_box(&v, "Quoted text \n second line");
    if (!a) a = node_box(&v, "Quoted text \nsecond line");
    CHECK(a != NULL);
    b = node_box(&v, "Round"); c = node_box(&v, "Stadium");
    CHECK(b && c && a);
    if (a && b && c) CHECK(cx(a) > cx(b) && cx(b) > cx(c));
    CHECK(count_kind(&v, EXD_LINE) == 8);
    {
        int loops = 0, both = 0;
        for (i = 0; i < v.n; i++) if (v.it[i].kind == EXD_LINE) { loops += v.it[i].npt == 4 && v.it[i].head_end; both += v.it[i].head_start && v.it[i].head_end; }
        CHECK(loops >= 1 && both >= 2);
    }
    CHECK(node_box(&v, "Double") && node_box(&v, "Double")->kind == EXD_DOUBLE_CIRCLE);
    CHECK(node_box(&v, "Para") && node_box(&v, "Para")->kind == EXD_PARALLELOGRAM && node_box(&v, "Alt") && node_box(&v, "Alt")->kind == EXD_PARALLELOGRAM_ALT);
    CHECK(node_box(&v, "Trap") && node_box(&v, "Trap")->kind == EXD_TRAPEZOID && node_box(&v, "Trap alt")->kind == EXD_TRAPEZOID_ALT);
    ex_diagram_free(d);

    d = parse_file("flow4");                              /* bottom to top, nested subgraphs, a cycle */
    v = view(d);
    {
        const ExDItem *x = node_box(&v, "X"), *y = node_box(&v, "Y"), *z = node_box(&v, "Z"), *w = node_box(&v, "W");
        const ExDItem *outer = NULL, *inner = NULL;
        CHECK(x && y && z && w);
        if (x && y && z && w) CHECK(cy(x) > cy(y) && cy(y) > cy(z) && cy(z) > cy(w));
        for (i = 0; i < v.n; i++) if (is_shape(&v.it[i]) && v.it[i].fill == EXD_C_PANEL) { if (!outer) outer = &v.it[i]; else inner = &v.it[i]; }
        CHECK(outer && inner && x && z);
        if (outer && inner && x && z) {
            CHECK(inside(inner, x->x, x->y, 0.01f) && inside(inner, x->x + x->w, x->y + x->h, 0.01f));   /* the inner box holds X and Y */
            CHECK(inside(outer, inner->x, inner->y, 0.01f) && inside(outer, inner->x + inner->w, inner->y + inner->h, 0.01f));
            CHECK(inside(outer, z->x, z->y, 0.01f) && !inside(outer, node_box(&v, "W")->x, node_box(&v, "W")->y, 0.0f));
        }
    }
    ex_diagram_free(d);

    {   /* short forms: ids alone, semicolons, a chain of three, quoted text with a bracket in it */
        ExDiagram *s = parse("graph TD; A-->B-->C; D[\"x]y\"]; A-- label -->D");
        View sv = view(s);
        CHECK(!ex_diagram_error(s) && count_kind(&sv, EXD_LINE) == 3);
        CHECK(find_text(&sv, "x]y") != NULL && find_text(&sv, "label") != NULL);
        ex_diagram_free(s);
    }
}

static const ExDItem *find_msg(const View *v, int dash, int head, int nth) {
    size_t i;
    for (i = 0; i < v->n; i++) {
        const ExDItem *l = &v->it[i];
        if (l->kind == EXD_LINE && l->npt == 2 && v->pts[l->pt0 + 1] == v->pts[l->pt0 + 3] && l->dash == dash && l->head_end == head && l->stroke == EXD_C_LINE && nth-- == 0) return l;
    }
    return NULL;
}

static void test_sequences(void) {
    ExDiagram *d = parse_file("seq1");
    View v = view(d);
    const ExDItem *alice, *bob, *m1, *m2, *note, *ping;
    size_t i;
    CHECK(ex_diagram_kind(d) == EXD_SEQUENCE && !ex_diagram_error(d));
    CHECK(count_texts(&v, "Alice") == 2 && count_texts(&v, "Bob") == 2);          /* boxes at the top and the bottom */
    alice = find_text(&v, "Alice"); bob = find_text(&v, "Bob");
    CHECK(alice && bob && alice->x < bob->x);
    {   /* the actor has the stadium shape and the participant the plain box */
        const ExDItem *ba = node_box(&v, "Alice"), *bb = node_box(&v, "Bob");
        CHECK(ba && bb && ba->kind == EXD_RECT && bb->kind == EXD_STADIUM);
    }
    {   /* two lifelines, dashed, from the top boxes to the bottom ones */
        int life = 0;
        for (i = 0; i < v.n; i++) { const ExDItem *l = &v.it[i]; if (l->kind == EXD_LINE && l->npt == 2 && l->dash == 1 && v.pts[l->pt0] == v.pts[l->pt0 + 2] && l->stroke == EXD_C_NODE_STROKE) life++; }
        CHECK(life == 2);
    }
    m1 = find_msg(&v, 0, EXD_H_ARROW, 0);                  /* A->>+B */
    m2 = find_msg(&v, 1, EXD_H_ARROW, 0);                  /* B-->>-A */
    CHECK(m1 && m2);
    if (m1 && m2) {
        float x0 = v.pts[m1->pt0], x1 = v.pts[m1->pt0 + 2], y1 = v.pts[m1->pt0 + 1], y2 = v.pts[m2->pt0 + 1];
        CHECK(fabsf(x0 - alice->x) < 0.05f);                              /* from Alice's lifeline */
        CHECK(fabsf(x1 - (bob->x - 0.25f)) < 0.05f);                      /* to the activation bar on Bob's */
        CHECK(y2 > y1 + 1.0f);
        CHECK(v.pts[m2->pt0] > v.pts[m2->pt0 + 2]);                       /* the answer goes back to the left */
    }
    CHECK(find_text(&v, "1. Hello Bob, how are you?") && find_text(&v, "2. Great!") && find_text(&v, "3. ping"));      /* autonumber */
    ping = find_msg(&v, 0, EXD_H_OPEN, 0);                                /* A-)B */
    CHECK(ping != NULL);
    CHECK(find_msg(&v, 1, EXD_H_CROSS, 0) != NULL);                       /* B--xA */
    {   /* the activation bar: a thin box on Bob's lifeline between the request and the answer */
        const ExDItem *bar = NULL;
        for (i = 0; i < v.n; i++) if (is_shape(&v.it[i]) && v.it[i].fill == EXD_C_ACCENT_FILL) bar = &v.it[i];
        CHECK(bar && bar->w < 0.6f && m1 && m2 && fabsf(bar->y - v.pts[m1->pt0 + 1]) < 0.05f && fabsf(bar->y + bar->h - v.pts[m2->pt0 + 1]) < 0.05f);
    }
    {   /* the loop frame holds its message, the alt frame holds its two parts, and a note sits over both lifelines */
        const ExDItem *loop = NULL, *alt = NULL;
        for (i = 0; i < v.n; i++) {
            const ExDItem *b = &v.it[i];
            if (b->kind == EXD_RECT && b->fill == EXD_C_NONE) { if (!loop) loop = b; else if (!alt) alt = b; }
        }
        CHECK(loop && alt && ping);
        if (loop && ping) CHECK(v.pts[ping->pt0 + 1] > loop->y && v.pts[ping->pt0 + 1] < loop->y + loop->h);
        if (loop && alt) CHECK(alt->y > loop->y + loop->h);
        CHECK(find_text(&v, "loop") && find_text(&v, "loop")->bold && find_text(&v, "[Every minute]") && find_text(&v, "[fail]"));
        note = node_box(&v, "A typical interaction");
        (void)note;
        {
            const ExDItem *t = find_text(&v, "A typical interaction");
            CHECK(t && t->x > alice->x && t->x < bob->x);
        }
    }
    ex_diagram_free(d);

    d = parse_file("seq2");
    v = view(d);
    CHECK(!ex_diagram_error(d));
    {
        const ExDItem *john = find_text(&v, "John"), *server = find_text(&v, "Server"), *db = find_text(&v, "Database"), *req = find_text(&v, "Request with a long message text that needs room");
        CHECK(john && server && db && req);
        if (john && server && req) {
            float w = ex_diagram_text_width(g_font, ex_diagram_text(d, req), req->tlen) * 0.95f;
            CHECK(server->x - john->x > w);                                  /* the column spacing makes room for the longest message */
        }
        CHECK(find_msg(&v, 0, EXD_H_CROSS, 0) != NULL);                      /* J-xS */
        CHECK(find_text(&v, "par") && find_text(&v, "critical") && find_text(&v, "[Branch two]") && find_text(&v, "[Network timeout]"));
        {   /* three bars: Server (nested twice? no: once) and Database, each between its activate and deactivate */
            int bars = 0;
            for (i = 0; i < v.n; i++) if (is_shape(&v.it[i]) && v.it[i].fill == EXD_C_ACCENT_FILL) bars++;
            CHECK(bars == 2);
        }
        {   /* a message to oneself is a loop of four points */
            int selfm = 0;
            for (i = 0; i < v.n; i++) if (v.it[i].kind == EXD_LINE && v.it[i].npt == 4) selfm++;
            CHECK(selfm == 1);
        }
        {   /* the notes: left of John, over Server */
            const ExDItem *l = find_text(&v, "left note"), *o = find_text(&v, "over one");
            CHECK(l && o && john && server && l->x < john->x && fabsf(o->x - server->x) < 0.05f);
        }
        {   /* messages go down the page in the order written */
            float last = -1;
            int n = 0;
            for (i = 0; i < v.n; i++) {
                const ExDItem *l = &v.it[i];
                if (l->kind == EXD_LINE && l->npt == 2 && v.pts[l->pt0 + 1] == v.pts[l->pt0 + 3] && l->stroke == EXD_C_LINE) { CHECK(v.pts[l->pt0 + 1] > last); last = v.pts[l->pt0 + 1]; n++; }
            }
            CHECK(n == 8);                                                  /* the ninth message is the one to oneself, a loop */
        }
    }
    ex_diagram_free(d);
}

static void test_errors(void) {
    static const char *const bad[] = {
        "", "   \n\n", "nonsense", "flowchart TD\nA -->", "flowchart TD\nA[open", "flowchart XX\nA-->B", "flowchart TD\n--> B", "flowchart TD\nA --- --- B",
        "flowchart TD\nA ?? B", "sequenceDiagram\nloop x\nA->>B: hi", "sequenceDiagram\nend", "sequenceDiagram\nA ~~> B: x", "sequenceDiagram\nNote over: x",
        "sequenceDiagram\nelse x", "sequenceDiagram\nNote above A: x", "sequenceDiagram\nA->>: x", "sequenceDiagram\nalt a\nend\nend", NULL
    };
    size_t i;
    char *big;
    ExDiagram *d;
    for (i = 0; bad[i]; i++) {
        d = parse(bad[i]);
        CHECK(d != NULL);
        if (d) {
            size_t n;
            if (!ex_diagram_error(d)) fprintf(stderr, "no error for: %s\n", bad[i]);
            CHECK(ex_diagram_error(d) != NULL && ex_diagram_error(d)[0]);
            ex_diagram_items(d, &n);
            CHECK(n == 0);
            ex_diagram_free(d);
        }
    }
    big = malloc(41000);
    memset(big, 'x', 41000);
    d = ex_diagram_parse(g_font, big, 41000);
    CHECK(d && ex_diagram_error(d));
    ex_diagram_free(d);
    {   /* more nodes than the limit; and a long chain under it still lays out */
        char *src = malloc(60000);
        size_t len = 0;
        int k;
        len += (size_t)snprintf(src, 60000, "flowchart TD\n");
        for (k = 0; k < 700; k++) len += (size_t)snprintf(src + len, 60000 - len, "N%d --> N%d\n", k, k + 1);
        d = ex_diagram_parse(g_font, src, len);
        CHECK(d && ex_diagram_error(d));
        ex_diagram_free(d);
        len = (size_t)snprintf(src, 60000, "flowchart TD\n");
        for (k = 0; k < 400; k++) len += (size_t)snprintf(src + len, 60000 - len, "N%d --> N%d\n", k, k + 1);
        d = ex_diagram_parse(g_font, src, len);
        CHECK(d && !ex_diagram_error(d) && ex_diagram_height(d) > 400.0f);
        ex_diagram_free(d);
        free(src);
    }
    free(big);
    d = parse("%% a comment\n---\ntitle: x\n---\nflowchart LR\n  A --> B");   /* front matter and comments before the type are skipped */
    CHECK(d && !ex_diagram_error(d) && ex_diagram_kind(d) == EXD_FLOWCHART);
    ex_diagram_free(d);
    d = ex_diagram_parse(NULL, "x", 1);                    /* no font: an error, not a crash */
    CHECK(d != NULL && ex_diagram_error(d) != NULL);
    ex_diagram_free(d);
}

static void test_cache(void) {
    ExDiagramCache *c = ex_diagcache_create();
    const char *s = "flowchart TD\nA-->B", *t = "flowchart LR\nA-->B";
    const ExDiagram *a, *b, *d;
    CHECK(c != NULL);
    ex_diagcache_begin(c);
    a = ex_diagcache_get(c, g_font, s, strlen(s));
    b = ex_diagcache_get(c, g_font, s, strlen(s));
    d = ex_diagcache_get(c, g_font, t, strlen(t));
    CHECK(a && a == b && d && d != a && ex_diagcache_misses(c) == 2 && ex_diagcache_count(c) == 2);
    ex_diagcache_begin(c);
    CHECK(ex_diagcache_lookup(c, g_font, s, strlen(s)) == a);
    ex_diagcache_begin(c);
    CHECK(ex_diagcache_count(c) == 1);
    ex_diagcache_begin(c);
    ex_diagcache_begin(c);
    CHECK(ex_diagcache_count(c) == 0);
    ex_diagcache_free(c);
}

static void test_random(void) {
    static const char *const bits[] = { "flowchart TD\n", "sequenceDiagram\n", "A", "B", "-->", "---", "-.->", "==>", "--x", "-)", "->>", "-->>", "[", "]", "(", ")", "{", "}", "((", "))", "|", "|x|",
        "subgraph s", "end", "loop x", "alt y", "else", "Note over A,B: n", "activate A", "deactivate A", "&", ";", "\n", " ", ": text", "participant P as Q", "autonumber", "\"", "<br/>", "%%", "~~~", "<-->", "A[\"q\"]", "o--o", "\xC3",
        "classDiagram\n", "class A {", "}", "A <|-- B", "A \"1\" *-- \"n\" B : x", "<<interface>> A", "stateDiagram-v2\n", "[*] --> A", "state S {", "state C <<choice>>", "note right of A : n", "erDiagram\n", "A ||--o{ B : l", "A {", "int id PK", "pie\n", "\"x\" : 5", "title t", "showData",
        "gantt\n", "section s", "T : a, 2024-01-01, 3d", "after a", "dateFormat YYYY-MM-DD", "milestone", "until a" };
    unsigned long long st = 88172645463325252ull;
    int iter;
    for (iter = 0; iter < 1500; iter++) {
        char buf[300];
        size_t len = 0, k, parts;
        ExDiagram *d;
        st ^= st << 13; st ^= st >> 7; st ^= st << 17;
        parts = 2 + (size_t)(st % 16);
        for (k = 0; k < parts; k++) {
            const char *b;
            size_t bl;
            st ^= st << 13; st ^= st >> 7; st ^= st << 17;
            b = bits[st % (sizeof bits / sizeof bits[0])];
            bl = strlen(b);
            if (len + bl < sizeof buf) { memcpy(buf + len, b, bl); len += bl; }
        }
        d = ex_diagram_parse(g_font, buf, len);
        CHECK(d != NULL);
        ex_diagram_free(d);
    }
}

/* ---- the reading view ---- */
static void ink(const uint8_t *rgb, int w, int h, ExColor bg, int *count) {
    int x, y;
    *count = 0;
    for (y = 0; y < h; y++) for (x = 0; x < w; x++) { const uint8_t *p = rgb + ((size_t)y * (size_t)w + (size_t)x) * 3; if (abs(p[0] - bg.r) + abs(p[1] - bg.g) + abs(p[2] - bg.b) > 60) (*count)++; }
}

static void test_reading(void) {
    ExRenderer *r;
    ExTheme theme;
    ExReadingView *v;
    ExColor bg;
    uint8_t *rgb;
    int w, h, n_ok = 0, n_bad = 0, i, draws = 0;
    const char *ok = "```mermaid\nflowchart TD\nA[Start] --> B[End]\n```\n", *bad = "```mermaid\nflowchart TD\nA -->\n```\n", *plain = "```c\nflowchart TD\nA[Start] --> B[End]\n```\n";
    float h_ok, h_bad, h_plain;
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    SDL_SetHint(SDL_HINT_RENDER_DRIVER, "software");
    r = ex_renderer_create("mermaid-reading", 600, 400);
    CHECK(r != NULL);
    if (!r) return;
    ex_theme_init_builtin(&theme, EX_THEME_DARK);
    bg = ex_theme_color(&theme, EX_COLOR_BACKGROUND);
    v = ex_readingview_create(ok, strlen(ok));
    ex_readingview_set_viewport(v, 0, 0, 600, 400);
    ex_renderer_clear(r, bg);
    ex_readingview_draw(v, r, &theme, 16.0f);
    h_ok = ex_readingview_content_height(v);
    rgb = ex_renderer_read_rgb(r, &w, &h);
    if (rgb) { ink(rgb, w, h, bg, &n_ok); free(rgb); }
    ex_readingview_free(v);
    v = ex_readingview_create(bad, strlen(bad));
    ex_readingview_set_viewport(v, 0, 0, 600, 400);
    ex_renderer_clear(r, bg);
    ex_readingview_draw(v, r, &theme, 16.0f);
    h_bad = ex_readingview_content_height(v);
    rgb = ex_renderer_read_rgb(r, &w, &h);
    if (rgb) { ink(rgb, w, h, bg, &n_bad); free(rgb); }
    ex_readingview_free(v);
    v = ex_readingview_create(plain, strlen(plain));
    ex_readingview_set_viewport(v, 0, 0, 600, 400);
    ex_renderer_clear(r, bg);
    ex_readingview_draw(v, r, &theme, 16.0f);
    h_plain = ex_readingview_content_height(v);
    ex_readingview_free(v);
    CHECK(n_ok > 200);                                  /* a diagram was drawn */
    CHECK(h_ok > h_plain + 20.0f);                      /* and it is taller than the same text as code */
    CHECK(h_bad > 0 && h_bad != h_ok);                  /* a bad diagram shows its source (and why) */
    { /* a note with many diagrams: a layout makes at most 3, the rest follow in the next frames, and it ends */
        char *big = malloc(20000);
        size_t len = 0;
        for (i = 0; i < 20; i++) len += (size_t)snprintf(big + len, 20000 - len, "```mermaid\nflowchart TD\nA%d --> B%d\n```\n\n", i, i);
        v = ex_readingview_create(big, len);
        ex_readingview_set_viewport(v, 0, 0, 600, 400);
        ex_renderer_clear(r, bg);
        ex_readingview_draw(v, r, &theme, 16.0f);
        CHECK(ex_readingview_diagram_pending(v) == 1);
        while (ex_readingview_diagram_pending(v) && draws < 50) { ex_readingview_draw(v, r, &theme, 16.0f); draws++; }
        CHECK(!ex_readingview_diagram_pending(v) && draws >= 5 && draws < 50);
        ex_readingview_free(v);
        free(big);
    }
    ex_renderer_destroy(r);
}


/* ===== 6d-iii: class, state, entity-relationship, pie and gantt ===== */
static int count_lines_with(const View *v, int hs, int he, int dash) {
    size_t i; int c = 0;
    for (i = 0; i < v->n; i++) if (v->it[i].kind == EXD_LINE && v->it[i].head_start == hs && v->it[i].head_end == he && v->it[i].dash == dash && v->it[i].stroke == EXD_C_LINE) c++;
    return c;
}
static int has_error(const char *src) {
    ExDiagram *d = parse(src);
    size_t n = 1;
    int bad;
    if (!d) return 0;
    ex_diagram_items(d, &n);
    bad = ex_diagram_error(d) != NULL && ex_diagram_error(d)[0] && n == 0;
    if (!bad) fprintf(stderr, "no error (or items left) for: %s\n", src);
    ex_diagram_free(d);
    return bad;
}
static int no_error(const char *src) {
    ExDiagram *d = parse(src);
    int ok = d && !ex_diagram_error(d);
    if (!ok && d) fprintf(stderr, "unexpected error for %s: %s\n", src, ex_diagram_error(d));
    ex_diagram_free(d);
    return ok;
}

static void test_class(void) {
    ExDiagram *d = parse_file("class1");
    View v = view(d);
    const ExDItem *animal, *dog, *duck, *owner, *flyer;
    size_t i;
    CHECK(ex_diagram_kind(d) == EXD_CLASS && !ex_diagram_error(d));
    test_no_overlap_and_endpoints("class1");
    animal = node_box(&v, "Animal"); dog = node_box(&v, "Dog"); duck = node_box(&v, "Duck"); owner = node_box(&v, "Owner"); flyer = node_box(&v, "Flyer");
    CHECK(animal && dog && duck && owner && flyer && node_box(&v, "Toy") && node_box(&v, "Food") && node_box(&v, "Wallet"));
    if (animal && dog && duck) CHECK(cy(animal) < cy(dog) && cy(animal) < cy(duck));     /* the parent written first is on top */
    CHECK(find_text(&v, "\xC2\xAB" "abstract\xC2\xBB") && find_text(&v, "\xC2\xAB" "interface\xC2\xBB"));
    CHECK(find_text(&v, "Animal")->bold);
    {   /* Animal's box holds its members and two separators (attributes | methods) */
        int seps = 0;
        CHECK(animal && find_text(&v, "+String name") && inside(animal, find_text(&v, "+makeSound() void")->x, find_text(&v, "+makeSound() void")->y, 0.0f));
        for (i = 0; i < v.n; i++) { const ExDItem *l = &v.it[i]; if (animal && l->kind == EXD_LINE && l->npt == 2 && fabsf(v.pts[l->pt0] - animal->x) < 0.01f && fabsf(v.pts[l->pt0 + 2] - (animal->x + animal->w)) < 0.01f) seps++; }
        CHECK(seps == 2);
        CHECK(find_text(&v, "+String name")->y < find_text(&v, "+makeSound() void")->y);
    }
    CHECK(find_text(&v, "+fly() void") != NULL && find_text(&v, "+int cash") != NULL);       /* `Name : member` lines */
    CHECK(count_lines_with(&v, EXD_H_TRIANGLE, 0, 0) == 2);                             /* <|-- twice */
    CHECK(count_lines_with(&v, 0, EXD_H_TRIANGLE, 1) == 1);                             /* ..|>  */
    CHECK(count_lines_with(&v, EXD_H_DIAMOND_FILLED, 0, 0) == 1 && count_lines_with(&v, EXD_H_DIAMOND, 0, 0) == 1);
    CHECK(count_lines_with(&v, 0, EXD_H_OPEN, 1) == 1 && count_lines_with(&v, 0, EXD_H_OPEN, 0) == 1);
    CHECK(find_text(&v, "inherits") && find_text(&v, "owns") && find_text(&v, "eats") && find_text(&v, "1") && find_text(&v, "0..*"));
    ex_diagram_free(d);
    {   /* generics, labels and the unknown */
        ExDiagram *g = parse("classDiagram\nclass Box~T~ {\n  +List~int~ items\n  +get(T) T\n}\nBox --> Shelf");
        View gv = view(g);
        CHECK(!ex_diagram_error(g) && find_text(&gv, "Box<T>") && find_text(&gv, "+List<int> items") && find_text(&gv, "+get(T) T"));
        ex_diagram_free(g);
    }
    {   /* `*` abstract is italic, `$` static underlined; the mark is not drawn (ISSUES 68) */
        ExDiagram *g = parse("classDiagram\nclass Shape {\n  +int count$\n  +area() double*\n  +make()$ Shape\n  +name\n}\nShape : +draw()*");
        View gv = view(g);
        const ExDItem *cnt = find_text(&gv, "+int count"), *area = find_text(&gv, "+area() double"), *mk = find_text(&gv, "+make() Shape"), *nm = find_text(&gv, "+name"), *dr = find_text(&gv, "+draw()");
        CHECK(!ex_diagram_error(g) && cnt && area && nm && dr && mk);
        CHECK(cnt && cnt->bold == EXD_TEXT_UNDERLINE && area && area->bold == EXD_TEXT_ITALIC && nm && nm->bold == 0 && dr && dr->bold == EXD_TEXT_ITALIC);
        CHECK(mk && mk->bold == EXD_TEXT_UNDERLINE && find_text(&gv, "+make()$ Shape") == NULL);   /* the mark right after `)` */
        CHECK(find_text(&gv, "+int count$") == NULL && find_text(&gv, "+area() double*") == NULL);
        ex_diagram_free(g);
    }
    {   /* notes (ISSUES 68): `note for` is a note box above its class with a dashed line to it, `\n` breaks its line; a free note stands alone */
        ExDiagram *g = parse("classDiagram\nclass Duck\nclass Egg\nDuck --> Egg\nnote for Duck \"can fly\\ncan swim\"\nnote \"From Duck till Zebra\"");
        View gv = view(g);
        const ExDItem *duck = node_box(&gv, "Duck"), *t = find_text(&gv, "can fly\ncan swim"), *free_t = find_text(&gv, "From Duck till Zebra"), *nb = NULL;
        int notes = 0, dashed = 0;
        CHECK(!ex_diagram_error(g) && duck && t && free_t);
        for (i = 0; i < gv.n; i++) {
            const ExDItem *it = &gv.it[i];
            if (it->kind == EXD_RECT && it->fill == EXD_C_NOTE_FILL) { notes++; if (t && inside(it, t->x, t->y, 0.01f)) nb = it; }
            if (it->kind == EXD_LINE && it->dash == 1 && it->head_end == 0 && it->head_start == 0) dashed++;
        }
        CHECK(notes == 2 && dashed == 1 && nb);
        if (nb && duck) CHECK(nb->y + nb->h < duck->y);                    /* above the class */
        ex_diagram_free(g);
        CHECK(has_error("classDiagram\nnote for") && has_error("classDiagram\nnote unquoted") && no_error("classDiagram\nnote \"alone\""));
    }
    CHECK(no_error("classDiagram\nclass A[\"Shown name\"]\nA : +x"));
    CHECK(has_error("classDiagram\nclass") && has_error("classDiagram\nA <|-- ") && has_error("classDiagram\nA \"1 --> B") && has_error("classDiagram\nclass A {\n+x")
          && has_error("classDiagram\nA ?? B") && has_error("classDiagram\nA --> B extra") && has_error("classDiagram\ndirection XX"));
}

static void test_state(void) {
    ExDiagram *d = parse_file("state1");
    View v = view(d);
    const ExDItem *still, *slow, *fast, *crash, *panel = NULL, *note = NULL, *choice = NULL;
    size_t i;
    int dots = 0;
    CHECK(ex_diagram_kind(d) == EXD_STATE && !ex_diagram_error(d));
    check_nodes("state1", 1);
    still = node_box(&v, "Still"); slow = node_box(&v, "Slow"); fast = node_box(&v, "Fast"); crash = node_box(&v, "Crash");
    CHECK(still && slow && fast && crash);
    for (i = 0; i < v.n; i++) {
        const ExDItem *b = &v.it[i];
        if (b->kind == EXD_ROUND && b->fill == EXD_C_PANEL) panel = b;
        if (b->kind == EXD_RECT && b->fill == EXD_C_NOTE_FILL) note = b;
        if (b->kind == EXD_DIAMOND) choice = b;
        if (b->kind == EXD_ELLIPSE && b->fill == EXD_C_LINE) dots++;
    }
    CHECK(panel && note && choice);
    CHECK(dots == 3);                                   /* the start of the diagram, the start of Moving, and the inner dot of the end */
    if (panel && slow && fast && crash) {
        CHECK(inside(panel, slow->x, slow->y, 0.01f) && inside(panel, fast->x + fast->w, fast->y + fast->h, 0.01f));   /* the composite holds its states */
        CHECK(!inside(panel, crash->x, crash->y, 0.0f) && cy(slow) < cy(fast));
        CHECK(find_text(&v, "Moving") && find_text(&v, "Moving")->bold);
    }
    CHECK(find_text(&v, "The resting state") && find_text(&v, "with a description"));
    if (still) CHECK(inside(still, find_text(&v, "The resting state")->x, find_text(&v, "The resting state")->y, 0.0f) && still->h > 3.0f);
    CHECK(find_text(&v, "Waiting for input") && note && find_text(&v, "Waiting for input")->x > note->x);
    CHECK(find_text(&v, "push") && find_text(&v, "stop") && find_text(&v, "accelerate") && find_text(&v, "brake") && find_text(&v, "ok") && find_text(&v, "fatal"));
    {   /* the dashed link from Still to its note */
        int dashed = 0;
        for (i = 0; i < v.n; i++) if (v.it[i].kind == EXD_LINE && v.it[i].dash == 1 && v.it[i].head_end == 0) dashed++;
        CHECK(dashed == 1);
    }
    ex_diagram_free(d);
    {   /* a note stands on the side it names, beside its state (ISSUES 68) */
        ExDiagram *g = parse("stateDiagram-v2\n[*] --> Alpha\nAlpha --> Beta\nnote right of Alpha : on the right\nnote left of Beta : on the left");
        View gv = view(g);
        const ExDItem *a = node_box(&gv, "Alpha"), *b = node_box(&gv, "Beta"), *nr = NULL, *nl = NULL, *tr = find_text(&gv, "on the right"), *tl = find_text(&gv, "on the left");
        CHECK(!ex_diagram_error(g) && a && b && tr && tl);
        for (i = 0; i < gv.n; i++) {
            const ExDItem *it = &gv.it[i];
            if (it->kind == EXD_RECT && it->fill == EXD_C_NOTE_FILL) { if (tr && inside(it, tr->x, tr->y, 0.01f)) nr = it; if (tl && inside(it, tl->x, tl->y, 0.01f)) nl = it; }
        }
        CHECK(nr && nl);
        if (nr && a) CHECK(nr->x > a->x + a->w && fabsf(cy(nr) - cy(a)) < 0.01f);
        if (nl && b) CHECK(nl->x + nl->w < b->x && fabsf(cy(nl) - cy(b)) < 0.01f);
        ex_diagram_free(g);
    }
    {   /* `--` splits a composite into concurrent regions: each has its own start, they are side by side with a dashed line between (ISSUES 68) */
        ExDiagram *g = parse("stateDiagram-v2\n[*] --> Active\nstate Active {\n  [*] --> NumOff\n  NumOff --> NumOn\n  --\n  [*] --> CapsOff\n  CapsOff --> CapsOn\n}");
        View gv = view(g);
        const ExDItem *a = node_box(&gv, "NumOff"), *b = node_box(&gv, "CapsOff"), *pan = NULL;
        int starts = 0, divs = 0;
        CHECK(!ex_diagram_error(g) && a && b);
        for (i = 0; i < gv.n; i++) {
            const ExDItem *it = &gv.it[i];
            if (it->kind == EXD_ELLIPSE && it->fill == EXD_C_LINE) starts++;
            if (it->kind == EXD_ROUND && it->fill == EXD_C_PANEL) pan = it;
        }
        CHECK(starts == 3);   /* the diagram's and one for each region */
        for (i = 0; i < gv.n; i++) {
            const ExDItem *it = &gv.it[i];
            if (it->kind == EXD_LINE && it->dash == 1 && it->npt == 2 && it->stroke == EXD_C_NODE_STROKE && fabsf(gv.pts[it->pt0] - gv.pts[it->pt0 + 2]) < 0.01f) {
                float xdiv = gv.pts[it->pt0];
                divs++;
                if (a && b) CHECK(a->x + a->w < xdiv && xdiv < b->x);   /* between the regions */
                if (pan) CHECK(inside(pan, xdiv, gv.pts[it->pt0 + 1], 0.01f) && inside(pan, xdiv, gv.pts[it->pt0 + 3], 0.01f));
            }
        }
        CHECK(divs == 1 && pan);
        if (a && b) CHECK(a->x + a->w < b->x && fabsf(a->y - b->y) < 0.01f);
        ex_diagram_free(g);
        CHECK(no_error("stateDiagram-v2\nstate A {\n  [*] --> X\n  --\n  --\n  [*] --> Y\n}\nstate B {\n direction LR\n [*] --> P\n --\n [*] --> Q\n}\n--\nA --> B"));
    }
    CHECK(no_error("stateDiagram\n[*] --> A\nA --> B : go\nB --> [*]\nstate \"Long name\" as L\nL --> A\nstate F <<fork>>\nA --> F\nF --> B\nnote left of A\n  two\n  lines\nend note"));
    CHECK(has_error("stateDiagram-v2\n[*] --> [*]") && has_error("stateDiagram-v2\nstate X {\n[*] --> A") && has_error("stateDiagram-v2\n}") && has_error("stateDiagram-v2\nnote right of A\ntext")
          && has_error("stateDiagram-v2\nA -> B") && has_error("stateDiagram-v2\nstate X <<weird>>") && has_error("stateDiagram-v2\nA --> ") && has_error("stateDiagram-v2\nnote above A : x"));
    {   /* the source is not NUL-terminated (a note's text is a slice of the file): a line ending in the middle of a keyword must not be read past its end */
        static const char *const cut[] = { "stateDiagram-v2\nstate X <<ch", "classDiagram\nclass A {\n<<abst", "erDiagram\nA ||--o", "gantt\nA : 2024-01-0", "pie\n\"A\" : 1.", "sequenceDiagram\nNote over", "flowchart TD\nA -- te" };
        size_t k;
        for (k = 0; k < sizeof cut / sizeof cut[0]; k++) {
            size_t len = strlen(cut[k]);
            char *b = malloc(len);
            ExDiagram *x;
            memcpy(b, cut[k], len);
            x = ex_diagram_parse(g_font, b, len);
            CHECK(x != NULL);
            ex_diagram_free(x);
            free(b);
        }
    }
    {   /* a transition from inside a composite to outside ends on the composite's box at the parent level */
        ExDiagram *c = parse("stateDiagram-v2\nstate G {\n  A --> B\n}\nB --> C\nC --> A");
        CHECK(c && !ex_diagram_error(c));
        ex_diagram_free(c);
    }
}

static void test_er(void) {
    ExDiagram *d = parse_file("er1");
    View v = view(d);
    const ExDItem *cust = node_box(&v, "CUSTOMER"), *order = node_box(&v, "ORDER");
    CHECK(ex_diagram_kind(d) == EXD_ER && !ex_diagram_error(d));
    test_no_overlap_and_endpoints("er1");
    CHECK(cust && order && node_box(&v, "PRODUCT") && node_box(&v, "LINE-ITEM") && node_box(&v, "REGION") && node_box(&v, "ACCOUNT"));
    CHECK(find_text(&v, "CUSTOMER")->bold && find_text(&v, "custNumber") && find_text(&v, "PK") && find_text(&v, "FK") && find_text(&v, "market sector"));
    if (cust && find_text(&v, "custNumber")) CHECK(inside(cust, find_text(&v, "custNumber")->x, find_text(&v, "custNumber")->y, 0.0f));
    CHECK(count_kind(&v, EXD_LINE) >= 5);
    CHECK(count_lines_with(&v, EXD_H_ONLY_ONE, EXD_H_ZERO_MANY, 0) == 1);          /* ||--o{ */
    CHECK(count_lines_with(&v, EXD_H_ONLY_ONE, EXD_H_ONE_MANY, 0) == 1);           /* ||--|{ */
    CHECK(count_lines_with(&v, EXD_H_ONLY_ONE, EXD_H_ZERO_ONE, 1) == 1);           /* ||..o| */
    CHECK(count_lines_with(&v, EXD_H_ZERO_MANY, EXD_H_ZERO_ONE, 0) == 1);          /* }o--o| */
    CHECK(count_lines_with(&v, EXD_H_ZERO_ONE, EXD_H_ONLY_ONE, 0) == 1);           /* |o--|| */
    CHECK(find_text(&v, "places") && find_text(&v, "contains") && find_text(&v, "appears in") && find_text(&v, "lives in") && find_text(&v, "has"));
    if (cust && order) CHECK(cy(cust) < cy(order));
    ex_diagram_free(d);
    CHECK(no_error("erDiagram\ndirection LR\nA ||--|| B : x\nA {\n int id PK, FK\n}\np[Person] ||--o{ A : \"has many\""));
    CHECK(has_error("erDiagram\nA ||--o B") && has_error("erDiagram\nA {\n int id") && has_error("erDiagram\nA {\n justone\n}") && has_error("erDiagram\nA {\n string x ZZ\n}")
          && has_error("erDiagram\nA ||==o{ B") && has_error("erDiagram\nA ||--o{") && has_error("erDiagram\nA ||--o{ B extra") && has_error("erDiagram\n-- nonsense"));
}

static void test_pie(void) {
    {   /* ISSUES 68: a long legend entry is broken onto lines, so the chart stays narrow (it was as wide as the name, and then shrunk) */
        ExDiagram *g = parse("pie\n\"A slice whose name is a whole sentence that goes on and on for a very long way indeed\" : 3\n\"Short\" : 1");
        View gv = view(g);
        size_t k;
        int broken = 0;
        CHECK(!ex_diagram_error(g) && ex_diagram_width(g) < 45.0f);
        for (k = 0; k < gv.n; k++) if (gv.it[k].kind == EXD_TEXT && strchr(ex_diagram_text(g, &gv.it[k]), '\n') && strstr(ex_diagram_text(g, &gv.it[k]), "A slice")) broken = 1;
        CHECK(broken && find_text(&gv, "Short") != NULL);
        ex_diagram_free(g);
    }

    ExDiagram *d = parse_file("pie1");
    View v = view(d);
    size_t i;
    int n = 0, texts = 0;
    float prev = 0, total = 0, first_span = 0;
    CHECK(ex_diagram_kind(d) == EXD_PIE && !ex_diagram_error(d));
    for (i = 0; i < v.n; i++) {
        const ExDItem *w = &v.it[i];
        if (w->kind != EXD_WEDGE) continue;
        if (n == 0) { CHECK(fabsf(w->a0) < 1e-4f); first_span = w->a1 - w->a0; }
        else CHECK(fabsf(w->a0 - prev) < 1e-4f);                                     /* contiguous, clockwise from the top */
        CHECK(w->a1 > w->a0 && w->w > 5.0f);
        prev = w->a1; total += w->a1 - w->a0; n++;
    }
    CHECK(n == 4 && fabsf(total - 6.2831853f) < 1e-3f);
    CHECK(fabsf(first_span / 6.2831853f - 50.05f / 108.02f) < 1e-3f);               /* the largest first */
    CHECK(find_text(&v, "46%") && find_text(&v, "40%") && find_text(&v, "9%") && find_text(&v, "5%"));
    CHECK(find_text(&v, "46%")->stroke == EXD_C_BEST);
    CHECK(find_text(&v, "Potassium [50.05]") && find_text(&v, "Calcium [42.96]") && find_text(&v, "Iron [5]"));
    CHECK(find_text(&v, "Key elements in Product X") && find_text(&v, "Key elements in Product X")->size > 1.0f);
    for (i = 0; i < v.n; i++) if (v.it[i].kind == EXD_TEXT) texts++;
    CHECK(texts >= 9);
    ex_diagram_free(d);
    {
        ExDiagram *p = parse("pie\n\"Only\" : 3");                              /* one slice is a full circle, and no showData means no values */
        View pv = view(p);
        CHECK(!ex_diagram_error(p) && count_kind(&pv, EXD_WEDGE) == 1 && pv.it[0].a1 - pv.it[0].a0 > 6.28f && find_text(&pv, "Only") && find_text(&pv, "100%"));
        ex_diagram_free(p);
    }
    CHECK(no_error("pie title Pets\n  \"Dogs\" : 386\n  \"Cats\" : 85.5\n  \"Rats\" : 15"));
    CHECK(has_error("pie") && has_error("pie\n\"A\" : -1") && has_error("pie\n\"A\" : x") && has_error("pie\n\"A : 1") && has_error("pie\n\"A\" : 0") && has_error("pie\nwords")
          && has_error("pie\n\"A\" 3") && has_error("pie frobnicate") && has_error("pie\n\"A\" : 1 2"));
}

static const ExDItem *bar_of(const View *v, const char *name) {   /* the bar whose text is inside it or just right of it */
    const ExDItem *t = find_text(v, name);
    size_t i;
    const ExDItem *best = NULL;
    if (!t) return NULL;
    for (i = 0; i < v->n; i++) {
        const ExDItem *b = &v->it[i];
        if ((b->kind == EXD_ROUND || b->kind == EXD_DIAMOND) && b->y <= t->y && t->y <= b->y + b->h && (t->x >= b->x - 0.01f)) { if (!best || b->x > best->x) { if (b->x <= t->x + 0.01f) best = b; } }
    }
    return best;
}

static void test_gantt(void) {
    ExDiagram *d = parse_file("gantt1");
    View v = view(d);
    const ExDItem *a, *b, *done, *crit, *last, *ms;
    CHECK(ex_diagram_kind(d) == EXD_GANTT && !ex_diagram_error(d));
    a = bar_of(&v, "A task"); b = bar_of(&v, "Another task"); done = bar_of(&v, "Done task"); crit = bar_of(&v, "Critical thing"); last = bar_of(&v, "The last one"); ms = bar_of(&v, "Milestone");
    CHECK(a && b && done && crit && last && ms && bar_of(&v, "Task in sec"));
    if (a && b) {
        CHECK(fabsf(b->x - (a->x + a->w)) < 0.02f);                                  /* after a1: starts where it ends */
        CHECK(fabsf(a->w / b->w - 30.0f / 20.0f) < 0.02f);                           /* widths follow the durations */
        CHECK(b->y > a->y);
    }
    if (done && crit) CHECK(fabsf(crit->x - (done->x + done->w)) < 0.02f);           /* after des1 */
    if (last && bar_of(&v, "Milestone")) CHECK(fabsf(last->w - 24.0f * (a->w / 30.0f)) < 0.05f && last->x > ms->x);    /* with no start: after the task before (the milestone) */
    CHECK(ms && ms->kind == EXD_DIAMOND && crit && crit->stroke == EXD_C_ERROR && crit->fill == EXD_C_ERROR && done && done->fill == EXD_C_NODE_FILL);
    CHECK(find_text(&v, "Section") && find_text(&v, "Section")->bold && find_text(&v, "Another") && find_text(&v, "A Gantt Diagram") && find_text(&v, "A Gantt Diagram")->size > 1.0f);
    {   /* axisFormat: month and day; ticks run left to right at equal distances */
        const ExDItem *t1 = find_text(&v, "Jan 03"), *t2 = find_text(&v, "Jan 08"), *t3 = find_text(&v, "Jan 13");
        CHECK(t1 && t2 && t3 && fabsf((t2->x - t1->x) - (t3->x - t2->x)) < 0.05f && t1->x < t2->x);
    }
    ex_diagram_free(d);
    {   /* the default axis format, leap day arithmetic and the weekday codes */
        ExDiagram *g = parse("gantt\ndateFormat YYYY-MM-DD\nT : 2024-02-28, 3d");
        View gv = view(g);
        CHECK(!ex_diagram_error(g) && find_text(&gv, "2024-02-28") && find_text(&gv, "2024-02-29") && find_text(&gv, "2024-03-01") && !find_text(&gv, "2024-02-30"));
        ex_diagram_free(g);
        g = parse("gantt\naxisFormat %a %A %j %y %e\nT : 2024-01-01, 2d");
        gv = view(g);
        CHECK(!ex_diagram_error(g) && find_text(&gv, "Mon Monday 001 24 1") && find_text(&gv, "Tue Tuesday 002 24 2"));
        ex_diagram_free(g);
    }
    CHECK(no_error("gantt\nsection S\nA : a, 2024-01-01, 2024-01-05\nC : c, 2024-01-10, 1w\nB : after a, until c\nD : milestone, 2024-01-03, 0d\nE : crit, 3h"));
    CHECK(has_error("gantt\nA no colon") && has_error("gantt\nA : abc") && has_error("gantt\nA : 2024-13-01, 1d") && has_error("gantt\nA : x, y, z, w, v, u, t, s, r")
          && has_error("gantt\ndateFormat YYYY-MM-DD\nA : a, after b, 1d\nB : b, after a, 1d"));
    /* what Mermaid accepts (2026-12-07): an ISO date whatever dateFormat says, an `after` of an unknown id (today), a title alone (an empty chart) */
    CHECK(no_error("gantt\ndateFormat DD-MM-YYYY\nA : 2024-01-01, 1d") && no_error("gantt\nA : after nothing, 1d") && no_error("gantt\ntitle only") && no_error("gantt\ndateFormat DD-MM-YYYY\nA : 05-01-2024, 1d"));
}

/* the syntax Mermaid's own documentation uses, which the first renderer refused (2026-12-07: every example of the seven kinds in Mermaid's docs parses) */
static void test_syntax(void) {
    ExDiagram *d;
    View v;
    /* flowchart: @{ shape, label }, a label over several lines, a Markdown string, a numbered character, a link's id and its attributes, a comment after a statement */
    d = parse("flowchart LR\n  A@{ shape: cyl, label: \"Data base\" }\n  B[\"`The **cat**\n    in the hat`\"]\n  C[\"I #9829; it\"]\n  A e1@--> B %% a comment\n  e1@{ animate: true }\n  B --> C\n  D@{ shape: lean-r,\n      label: \"Two lines of attributes\" }");
    v = view(d);
    CHECK(!ex_diagram_error(d));
    CHECK(node_box(&v, "Data base") && node_box(&v, "Data base")->kind == EXD_CYLINDER);
    CHECK(find_text(&v, "The cat\nin the hat") != NULL);
    CHECK(find_text(&v, "I \xE2\x99\xA5 it") != NULL);
    CHECK(node_box(&v, "Two lines of attributes") && node_box(&v, "Two lines of attributes")->kind == EXD_PARALLELOGRAM);
    CHECK(!find_text(&v, "e1") && count_kind(&v, EXD_LINE) == 2);
    ex_diagram_free(d);
    /* entity-relationship: words for cardinalities, a quoted name, :::class, groups, no spaces around the relation */
    d = parse("erDiagram\n  CAR only one to zero or more DRIVER : allows\n  PERSON many(0) optionally to 1+ DRIVER : is\n  \"This is quoted\"\n  subgraph G [A group]\n    X:::cls ||--o{ Y : has\n  end\n  id1||--||id2 : label\n  classDef cls fill:#f96");
    v = view(d);
    CHECK(!ex_diagram_error(d) && find_text(&v, "This is quoted") && find_text(&v, "allows") && find_text(&v, "is") && find_text(&v, "id1") && find_text(&v, "id2") && !find_text(&v, "G"));
    {
        size_t i; int dashed = 0;
        for (i = 0; i < v.n; i++) if (v.it[i].kind == EXD_LINE && v.it[i].dash == 1) dashed++;
        CHECK(dashed == 1);
    }
    ex_diagram_free(d);
    /* class: names in backticks, a relation with a head at both ends, a lollipop */
    d = parse("classDiagram\n  class `Animal Class!`\n  `Animal Class!` --> `Car Class`\n  Animal <|--|> Zebra\n  bar ()-- foo");
    v = view(d);
    CHECK(!ex_diagram_error(d) && find_text(&v, "Animal Class!") && find_text(&v, "Car Class") && find_text(&v, "Zebra"));
    {
        size_t i; int both = 0, lolly = 0;
        for (i = 0; i < v.n; i++) if (v.it[i].kind == EXD_LINE) { if (v.it[i].head_start == EXD_H_TRIANGLE && v.it[i].head_end == EXD_H_TRIANGLE) both++; if (v.it[i].head_start == EXD_H_CIRCLE || v.it[i].head_end == EXD_H_CIRCLE) lolly++; }
        CHECK(both == 1 && lolly == 1);
    }
    ex_diagram_free(d);
    /* sequence: a message with a head at both ends, central connections */
    d = parse("sequenceDiagram\n  Alice<<->>John: both\n  Alice()->>()John: hi");
    v = view(d);
    CHECK(!ex_diagram_error(d) && find_msg(&v, 0, EXD_H_ARROW, 0) && find_msg(&v, 0, EXD_H_ARROW, 0)->head_start == EXD_H_ARROW && find_msg(&v, 0, EXD_H_ARROW, 1) && find_msg(&v, 0, EXD_H_ARROW, 1)->head_start == 0);
    ex_diagram_free(d);
    CHECK(no_error("stateDiagram-v2\n  [*] --> Still\n  Still --> Moving %% another comment\n  Moving --> [*]"));
}

static float tick_x(const View *v, const char *label) { const ExDItem *t = find_text(v, label); return t ? t->x : -1.0f; }

/* gantt: any dateFormat, times of day, after and until that name a later task, excluded days, inclusive ends, vertical markers, compact rows, tick intervals */
static void test_gantt_dates(void) {
    ExDiagram *d, *e;
    View v, w;
    const ExDItem *a, *b;
    d = parse("gantt\n  dateFormat HH:mm\n  axisFormat %H:%M\n  Start : milestone, m1, 17:49, 2m\n  Task A : 10m\n  Task B : 5m\n  Line : vert, v1, 17:55, 0m");
    v = view(d);
    CHECK(!ex_diagram_error(d) && find_text(&v, "17:50") && find_text(&v, "Task A") && find_text(&v, "Line"));
    ex_diagram_free(d);
    d = parse("gantt\n  dateFormat DD.MM.YYYY\n  axisFormat %d %b\n  A : a, 01.03.2024, until b\n  B : b, 05.03.2024, 2d");
    v = view(d);
    CHECK(!ex_diagram_error(d) && find_text(&v, "01 Mar") && find_text(&v, "05 Mar"));
    ex_diagram_free(d);
    CHECK(no_error("gantt\n  dateFormat X\n  axisFormat %s\n  71 : 0, 71\n  36 : 0, 36"));
    CHECK(no_error("gantt\n  dateFormat YYYY\n  A : a1, 1900, 1930\n  B : after a1, 5y"));
    /* a 2-day task that starts on a Friday ends on Tuesday when weekends are excluded */
    d = parse("gantt\n  dateFormat YYYY-MM-DD\n  axisFormat %a\n  tickInterval 1day\n  todayMarker off\n  excludes weekends\n  A : 2024-01-05, 2d");
    e = parse("gantt\n  dateFormat YYYY-MM-DD\n  axisFormat %a\n  tickInterval 1day\n  todayMarker off\n  A : 2024-01-05, 2d");
    v = view(d); w = view(e);
    CHECK(!ex_diagram_error(d) && find_text(&v, "Tue") && !find_text(&w, "Tue") && find_text(&w, "Sun"));
    ex_diagram_free(d); ex_diagram_free(e);
    /* weekend friday: Friday and Saturday are the weekend, so a task from Thursday for 2 days ends on Monday */
    d = parse("gantt\n  dateFormat YYYY-MM-DD\n  axisFormat %a\n  tickInterval 1day\n  excludes weekends\n  weekend friday\n  A : 2024-01-04, 2d");
    v = view(d);
    CHECK(!ex_diagram_error(d) && find_text(&v, "Mon") && !find_text(&v, "Tue"));
    ex_diagram_free(d);
    /* inclusiveEndDates: an end date counts as a whole day */
    d = parse("gantt\n  dateFormat YYYY-MM-DD\n  axisFormat %d\n  tickInterval 1day\n  inclusiveEndDates\n  A : 2024-01-01, 2024-01-03");
    v = view(d);
    CHECK(!ex_diagram_error(d) && find_text(&v, "04"));
    ex_diagram_free(d);
    /* compact: two tasks that do not overlap share a row */
    d = parse("gantt\n  dateFormat YYYY-MM-DD\n  displayMode compact\n  A : 2024-01-01, 2d\n  B : 2024-01-05, 2d");
    e = parse("gantt\n  dateFormat YYYY-MM-DD\n  A : 2024-01-01, 2d\n  B : 2024-01-05, 2d");
    v = view(d); w = view(e);
    a = node_box(&v, "A"); b = node_box(&v, "B");
    CHECK(!ex_diagram_error(d) && ex_diagram_height(d) < ex_diagram_height(e) - 1.0f);
    (void)a; (void)b;
    ex_diagram_free(d); ex_diagram_free(e);
    /* tickInterval 1week starts the weeks on `weekday` */
    d = parse("gantt\n  dateFormat YYYY-MM-DD\n  axisFormat %a %d\n  tickInterval 1week\n  weekday monday\n  A : 2024-01-03, 20d");
    v = view(d);
    CHECK(!ex_diagram_error(d) && find_text(&v, "Mon 08") && find_text(&v, "Mon 15") && tick_x(&v, "Mon 08") < tick_x(&v, "Mon 15"));
    ex_diagram_free(d);
}

/* ===== styles, titles, curves and links (Mermaid like Obsidian, batch 2) ===== */
static const ExDItem *shape_under(const View *v, const char *text) {   /* the shape drawn last under a text's anchor */
    const ExDItem *t = find_text(v, text);
    size_t i, k;
    if (!t) return NULL;
    k = (size_t)(t - v->it);
    for (i = k; i-- > 0;) if (is_shape(&v->it[i]) && inside(&v->it[i], t->x, t->y, 0.01f)) return &v->it[i];
    return NULL;
}
static uint32_t custom_of(const ExDiagram *d, int role) { uint32_t c = 0; return ex_diagram_custom_color(d, role, &c) ? c : 0; }
static int line_custom(const View *v, uint32_t rgba) {
    size_t i; int c = 0;
    for (i = 0; i < v->n; i++) if (v->it[i].kind == EXD_LINE && v->it[i].stroke >= EXD_C_CUSTOM && custom_of(v->d, v->it[i].stroke) == rgba) c++;
    return c;
}
static int g_link_hits; static char g_link_target[64]; static int g_link_kind;
static void on_link(ExRSpanKind kind, const char *target, void *user) { (void)user; g_link_hits++; g_link_kind = (int)kind; snprintf(g_link_target, sizeof g_link_target, "%s", target ? target : ""); }

static void test_styles(void) {
    ExDiagram *d;
    View v;
    const ExDItem *b, *t;
    /* flowchart: classDef, class, :::, style, linkStyle, classDef default */
    d = parse("flowchart LR\nclassDef hot fill:#f00,color:#fff\nclassDef default stroke:#123456\nA[Alpha] --> B[Beta]\nB --> C[Gamma]:::hot\nclass A hot\nstyle B stroke:#00f,stroke-width:4px\nlinkStyle 1 stroke:#0f0,stroke-dasharray: 5 5\n");
    CHECK(!ex_diagram_error(d));
    v = view(d);
    b = shape_under(&v, "Alpha"); t = find_text(&v, "Alpha");
    CHECK(b && custom_of(d, b->fill) == 0xFF0000FFu);
    CHECK(t && custom_of(d, t->stroke) == 0xFFFFFFFFu);
    b = shape_under(&v, "Gamma");
    CHECK(b && custom_of(d, b->fill) == 0xFF0000FFu);
    b = shape_under(&v, "Beta");
    CHECK(b && custom_of(d, b->stroke) == 0x0000FFFFu && b->width > 0.2f && b->width < 0.3f);
    CHECK(b && b->fill == EXD_C_NODE_FILL);
    CHECK(shape_under(&v, "Alpha") && custom_of(d, shape_under(&v, "Alpha")->stroke) == 0x123456FFu);   /* the default class */
    CHECK(line_custom(&v, 0x00FF00FFu) == 1);
    ex_diagram_free(d);
    /* state, class and ER diagrams */
    d = parse("stateDiagram-v2\nclassDef bad fill:#f00\n[*] --> Calm\nCalm --> Angry:::bad\nstyle Calm fill:rgb(0,0,255)\n");
    v = view(d);
    CHECK(!ex_diagram_error(d));
    CHECK(shape_under(&v, "Angry") && custom_of(d, shape_under(&v, "Angry")->fill) == 0xFF0000FFu);
    CHECK(shape_under(&v, "Calm") && custom_of(d, shape_under(&v, "Calm")->fill) == 0x0000FFFFu);
    ex_diagram_free(d);
    d = parse("classDiagram\nclass Animal\nclass Duck\nAnimal <|-- Duck\nstyle Animal fill:#0f0\nclassDef blue fill:#00f\nclass Duck:::blue\n");
    v = view(d);
    CHECK(!ex_diagram_error(d));
    CHECK(shape_under(&v, "Animal") && custom_of(d, shape_under(&v, "Animal")->fill) == 0x00FF00FFu);
    CHECK(shape_under(&v, "Duck") && custom_of(d, shape_under(&v, "Duck")->fill) == 0x0000FFFFu);
    ex_diagram_free(d);
    d = parse("erDiagram\nCUSTOMER ||--o{ ORDER : places\nstyle CUSTOMER fill:hsl(120, 100%, 50%)\n");
    v = view(d);
    CHECK(!ex_diagram_error(d));
    CHECK(shape_under(&v, "CUSTOMER") && custom_of(d, shape_under(&v, "CUSTOMER")->fill) == 0x00FF00FFu);
    ex_diagram_free(d);
    /* sequence: `rect` colors a band, `box` groups participants with a color and a title; text on a light color takes the dark text */
    d = parse("sequenceDiagram\nbox Aqua Team\nparticipant A\nparticipant B\nend\nparticipant C\nrect rgb(250, 250, 250)\nA->>C: hello\nend\n");
    v = view(d);
    CHECK(!ex_diagram_error(d));
    CHECK(shape_under(&v, "Team") && custom_of(d, shape_under(&v, "Team")->fill) == 0x00FFFFFFu);
    t = find_text(&v, "hello");
    CHECK(shape_under(&v, "hello") && custom_of(d, shape_under(&v, "hello")->fill) == 0xFAFAFAFFu);
    CHECK(t && t->stroke == EXD_C_BEST);
    {   /* the group spans A and B, not C */
        const ExDItem *g = shape_under(&v, "Team"), *a = node_box(&v, "A"), *c = node_box(&v, "C");
        CHECK(g && a && c && a->x >= g->x && a->x + a->w <= g->x + g->w && c->x > g->x + g->w);
    }
    ex_diagram_free(d);
}

static void test_titles_curves_links(void) {
    ExDiagram *d;
    View v;
    const ExDItem *t;
    size_t i;
    float x, y, w, h;
    const char *target;
    int ext;
    /* the front matter's title, above everything */
    d = parse("---\ntitle: \"My: flow\"\nconfig:\n  theme: dark\n---\nflowchart TD\nA --> B\n");
    v = view(d);
    CHECK(!ex_diagram_error(d));
    t = find_text(&v, "My: flow");
    CHECK(t != NULL);
    if (t) for (i = 0; i < v.n; i++) if (&v.it[i] != t && v.it[i].kind != EXD_LINE) CHECK(v.it[i].y > t->y);
    ex_diagram_free(d);
    d = parse("sequenceDiagram\ntitle Hello there\nA->>B: x\n");
    v = view(d);
    CHECK(find_text(&v, "Hello there") != NULL);
    ex_diagram_free(d);
    d = parse("---\ntitle: Slices\n---\npie\n\"a\" : 1\n\"b\" : 2\n");   /* a pie draws the title itself, once */
    v = view(d);
    CHECK(count_texts(&v, "Slices") == 1);
    ex_diagram_free(d);
    /* links are curved: a link over two ranks is a smooth line of many points */
    d = parse("flowchart TD\nA --> B --> C\nA --> C\n");
    v = view(d);
    {
        int curved = 0;
        for (i = 0; i < v.n; i++) if (v.it[i].kind == EXD_LINE && v.it[i].npt > 8) curved++;
        CHECK(curved >= 1);
    }
    ex_diagram_free(d);
    /* Obsidian's internal links and Mermaid's click href */
    d = parse("flowchart LR\nA[Start here] --> B[Site] --> C[Script] --> D[Plain]\nclass A internal-link;\nclick B href \"https://example.org\"\nclick C call alert()\nclick D \"Other note\"\n");
    v = view(d);
    CHECK(!ex_diagram_error(d));
    CHECK(ex_diagram_link_count(d) == 3);
    CHECK(ex_diagram_link(d, 0, &x, &y, &w, &h, &target, &ext) && !strcmp(target, "Start here") && ext == 0);
    t = find_text(&v, "Start here");
    CHECK(t && t->x >= x && t->x <= x + w && t->y >= y && t->y <= y + h && t->stroke == EXD_C_LINK);
    CHECK(ex_diagram_link(d, 1, &x, &y, &w, &h, &target, &ext) && !strcmp(target, "https://example.org") && ext == 1);
    CHECK(ex_diagram_link(d, 2, &x, &y, &w, &h, &target, &ext) && !strcmp(target, "Other note") && ext == 0);
    CHECK(!ex_diagram_link(d, 3, &x, &y, &w, &h, &target, &ext));
    t = find_text(&v, "Script");
    CHECK(t && t->stroke == EXD_C_TEXT);
    ex_diagram_free(d);
    {   /* a click in the reading view follows the node's link */
        const char *src = "```mermaid\nflowchart LR\nA[Start here] --> B[Other]\nclass A internal-link\n```\n";
        ExRenderer *r;
        ExTheme theme;
        ExReadingView *rv;
        int px, py, tried = 0;
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
        SDL_SetHint(SDL_HINT_RENDER_DRIVER, "software");
        r = ex_renderer_create("mermaid-links", 600, 300);
        CHECK(r != NULL);
        if (!r) return;
        ex_theme_init_builtin(&theme, EX_THEME_DARK);
        rv = ex_readingview_create(src, strlen(src));
        ex_readingview_set_viewport(rv, 0, 0, 600, 300);
        ex_readingview_set_link_handler(rv, on_link, NULL);
        ex_readingview_draw(rv, r, &theme, 16.0f);
        g_link_hits = 0;
        for (py = 0; py < 300; py += 4)
            for (px = 0; px < 600; px += 4) {
                ex_readingview_mouse(rv, EX_MOUSE_DOWN, (float)px, (float)py);
                ex_readingview_mouse(rv, EX_MOUSE_UP, (float)px, (float)py);
                tried++;
            }
        CHECK(g_link_hits > 10 && g_link_hits < tried / 10);
        CHECK(!strcmp(g_link_target, "Start here") && g_link_kind == EX_RSK_LINK_INTERNAL);
        ex_readingview_free(rv);
        ex_renderer_destroy(r);
    }
}

/* subgraphs are blocks: a box never covers a node outside it, and `direction` inside a subgraph with no link across its edge is kept */
static int boxes_clear(const char *src) {
    ExDiagram *d = parse(src);
    View v = view(d);
    size_t i, k;
    int bad = 0;
    if (ex_diagram_error(d)) { ex_diagram_free(d); return 0; }
    for (i = 0; i < v.n; i++) {
        const ExDItem *b = &v.it[i];
        if (b->kind != EXD_ROUND || b->fill != EXD_C_PANEL) continue;
        for (k = 0; k < v.n; k++) {
            const ExDItem *o = &v.it[k];
            int cross, in;
            if (k == i || !is_shape(o) || (o->fill != EXD_C_NODE_FILL && o->fill != EXD_C_PANEL)) continue;
            cross = o->x < b->x + b->w - 0.05f && b->x < o->x + o->w - 0.05f && o->y < b->y + b->h - 0.05f && b->y < o->y + o->h - 0.05f;
            in = o->x >= b->x - 0.05f && o->y >= b->y - 0.05f && o->x + o->w <= b->x + b->w + 0.05f && o->y + o->h <= b->y + b->h + 0.05f;
            if (o->fill == EXD_C_PANEL) in = in || (b->x >= o->x - 0.05f && b->y >= o->y - 0.05f && b->x + b->w <= o->x + o->w + 0.05f && b->y + b->h <= o->y + o->h + 0.05f);
            if (cross && !in) bad++;
        }
    }
    ex_diagram_free(d);
    return bad == 0;
}
static void test_clusters(void) {
    ExDiagram *d;
    View v;
    CHECK(boxes_clear("flowchart LR\nsubgraph Client\nUI[Web app]\nCache[(Local cache)]\nend\nsubgraph Services\nAPI[API gateway]\nAuth[Auth service]\nOrders[Order service]\nend\n"
                      "subgraph Storage\nDB[(Orders DB)]\nend\nUI --> API\nUI --> Cache\nAPI --> Auth\nAPI --> Orders\nOrders --> DB\nAuth -. token .-> UI\n"));
    CHECK(boxes_clear("flowchart TB\nc1-->a2\nsubgraph one\na1-->a2\nend\nsubgraph two\nb1-->b2\nend\nsubgraph three\nc1-->c2\nend\none --> two\nthree --> two\ntwo --> c2\n"));
    CHECK(boxes_clear("flowchart TB\nA --> B\nsubgraph S1\nB --> C\nsubgraph S2\nC --> D\nend\nend\nA --> E --> D\nE --> F\n"));
    /* a link from outside to a node in a subgraph comes in beside the other nodes, not through them */
    d = parse("flowchart TB\nc1-->a2\nsubgraph one\na1-->a2\nend\n");
    v = view(d);
    {
        const ExDItem *a1 = node_box(&v, "a1");
        size_t i;
        int through = 0;
        for (i = 0; i < v.n && a1; i++) {
            uint32_t k;
            if (v.it[i].kind != EXD_LINE) continue;
            for (k = 0; k < v.it[i].npt; k++) if (inside(a1, v.pts[v.it[i].pt0 + 2 * k], v.pts[v.it[i].pt0 + 2 * k + 1], -0.05f)) through++;
        }
        CHECK(a1 && through == 0);
    }
    ex_diagram_free(d);
    /* `direction LR` in a subgraph of a top-to-bottom chart: its nodes side by side */
    d = parse("flowchart TB\nsubgraph S\ndirection LR\nP --> Q --> R\nend\nT --> U\n");
    v = view(d);
    CHECK(!ex_diagram_error(d));
    {
        const ExDItem *p = node_box(&v, "P"), *q = node_box(&v, "Q"), *t = node_box(&v, "T"), *u = node_box(&v, "U");
        CHECK(p && q && t && u && fabsf(cy(p) - cy(q)) < 0.01f && cx(q) > cx(p) + 1.0f);
        CHECK(t && u && cy(u) > cy(t) + 1.0f);
    }
    ex_diagram_free(d);
    /* a link across the subgraph's edge: its direction is the chart's, as in Mermaid */
    d = parse("flowchart TB\nsubgraph S\ndirection LR\nP --> Q\nend\nX --> P\n");
    v = view(d);
    { const ExDItem *p = node_box(&v, "P"), *q = node_box(&v, "Q"); CHECK(p && q && cy(q) > cy(p) + 1.0f); }
    ex_diagram_free(d);
}

/* ===== new kinds (2026-12-07): mind map, timeline, user journey, quadrant chart ===== */
static void test_new_kinds(void) {
    ExDiagram *d;
    View v;
    const ExDItem *a, *b, *r;
    test_golden("mind1"); test_golden("time1"); test_golden("journey1"); test_golden("quad1");
    /* mind map: depth from the indentation, the root in the middle, branches on both sides, children beside their parent */
    d = parse("mindmap\n  Root\n    A\n      A1\n      A2\n    B\n    C\n      C1\n");
    v = view(d);
    CHECK(ex_diagram_kind(d) == EXD_MINDMAP && !ex_diagram_error(d));
    r = shape_under(&v, "Root"); a = shape_under(&v, "A"); b = shape_under(&v, "B");
    CHECK(r && a && b && cx(a) > cx(r) && cx(b) < cx(r));        /* A to the right, B (the shorter side then) to the left */
    {
        const ExDItem *a1 = shape_under(&v, "A1"), *a2 = shape_under(&v, "A2"), *c1 = shape_under(&v, "C1"), *c = shape_under(&v, "C");
        CHECK(a1 && a2 && a && cx(a1) > cx(a) && fabsf(a1->x - a2->x) < 0.01f && cy(a1) < cy(a2));
        CHECK(c && c1 && cx(c) < cx(r) && cx(c1) < cx(c));          /* the left side was shorter again */
        CHECK(count_kind(&v, EXD_LINE) == 6);
    }
    ex_diagram_free(d);
    d = parse("mindmap\n  root((Round))\n    s[Square]\n    h{{Hex}}\n    plain\n");
    v = view(d);
    CHECK(shape_under(&v, "Round") && shape_under(&v, "Round")->kind == EXD_ELLIPSE);
    CHECK(shape_under(&v, "Square") && shape_under(&v, "Square")->kind == EXD_RECT);
    CHECK(shape_under(&v, "Hex") && shape_under(&v, "Hex")->kind == EXD_HEXAGON);
    ex_diagram_free(d);
    CHECK(has_error("mindmap\n  A\n  B\n"));                     /* two roots */
    CHECK(no_error("mindmap\n  id1[\"`**Root** with\na second line`\"]\n    id2[child]\n"));
    /* timeline: periods in a row, their events below in order, a `:` line adds to the period above */
    d = parse("timeline\ntitle T\n2002 : LinkedIn\n2004 : Facebook\n     : Google\n2005 : YouTube : Vimeo\n");
    v = view(d);
    CHECK(ex_diagram_kind(d) == EXD_TIMELINE && !ex_diagram_error(d));
    {
        const ExDItem *p1 = shape_under(&v, "2002"), *p2 = shape_under(&v, "2004"), *fb = shape_under(&v, "Facebook"), *go = shape_under(&v, "Google"), *vi = shape_under(&v, "Vimeo");
        CHECK(p1 && p2 && cx(p2) > cx(p1) + 1.0f);
        CHECK(fb && go && p2 && fabsf(cx(fb) - cx(p2)) < 0.01f && cy(go) > cy(fb) && cy(fb) > cy(p2));
        CHECK(vi && shape_under(&v, "2005") && fabsf(cx(vi) - cx(shape_under(&v, "2005"))) < 0.01f);
        CHECK(find_text(&v, "T") != NULL);
    }
    ex_diagram_free(d);
    CHECK(has_error("timeline\n: orphan\n"));
    /* journey: a happier score sits higher; actors listed once */
    d = parse("journey\ntitle Day\nsection Morning\nTea: 5: Me\nWork: 1: Me, Cat\nsection Evening\nRest: 3: Cat\n");
    v = view(d);
    CHECK(ex_diagram_kind(d) == EXD_JOURNEY && !ex_diagram_error(d));
    {
        const ExDItem *s5 = find_text(&v, "5"), *s1 = find_text(&v, "1"), *s3 = find_text(&v, "3");
        CHECK(s5 && s1 && s3 && s5->y < s3->y && s3->y < s1->y);
        CHECK(count_texts(&v, "Me") == 1 && count_texts(&v, "Cat") == 1 && find_text(&v, "Morning") && find_text(&v, "Evening"));
    }
    ex_diagram_free(d);
    CHECK(has_error("journey\nTea: 9: Me\n"));
    CHECK(has_error("journey\nTea\n"));
    /* quadrant chart: (0,0) bottom left, (1,1) top right; a point's own color */
    d = parse("quadrantChart\nx-axis Low --> High\ny-axis Bad --> Good\nquadrant-1 Win\nP1: [0.1, 0.1]\nP2: [0.9, 0.9] radius: 16, color: #ff0000\n");
    v = view(d);
    CHECK(ex_diagram_kind(d) == EXD_QUADRANT && !ex_diagram_error(d));
    {
        const ExDItem *p1 = NULL, *p2 = NULL, *t1 = find_text(&v, "P1"), *t2 = find_text(&v, "P2"), *win = find_text(&v, "Win");
        size_t i;
        for (i = 0; i < v.n; i++) if (v.it[i].kind == EXD_ELLIPSE) { if (!p1) p1 = &v.it[i]; else p2 = &v.it[i]; }
        CHECK(p1 && p2 && t1 && t2 && cx(p2) > cx(p1) + 10.0f && cy(p2) < cy(p1) - 10.0f);
        CHECK(p2 && custom_of(d, p2->fill) == 0xFF0000FFu && p2->w > 1.9f && p2->w < 2.1f);
        CHECK(win && p2 && win->x > cx(p1));
        CHECK(find_text(&v, "Low") && find_text(&v, "High") && find_text(&v, "Bad") && find_text(&v, "Good"));
    }
    ex_diagram_free(d);
    CHECK(has_error("quadrantChart\nP: [1.5, 0.2]\n"));
}

static void test_git_xy(void) {
    ExDiagram *d;
    View v;
    size_t i;
    test_golden("git1"); test_golden("git2"); test_golden("xy1"); test_golden("xy2");
    /* git graph: a column for every commit in order, a lane for every branch, a merge is a ring, labels from id and msg, tags */
    d = parse("gitGraph\ncommit id: \"A\"\nbranch dev\ncommit id: \"B\" tag: \"v1\"\ncheckout main\ncommit id: \"C\" type: HIGHLIGHT\nmerge dev id: \"M\"\n");
    v = view(d);
    CHECK(ex_diagram_kind(d) == EXD_GITGRAPH && !ex_diagram_error(d));
    {
        const ExDItem *a = find_text(&v, "A"), *b = find_text(&v, "B"), *c = find_text(&v, "C"), *m = find_text(&v, "M");
        const ExDItem *ring = NULL, *square = NULL;
        CHECK(a && b && c && m && a->x < b->x && b->x < c->x && c->x < m->x);
        CHECK(a && b && b->y > a->y + 1.0f && fabsf(c->y - a->y) < 0.01f && fabsf(m->y - a->y) < 0.01f);   /* dev below main; C and M on main */
        for (i = 0; i < v.n; i++) { if (v.it[i].kind == EXD_ELLIPSE && v.it[i].fill == EXD_C_PANEL) ring = &v.it[i]; if (v.it[i].kind == EXD_RECT && v.it[i].w < 1.5f) square = &v.it[i]; }
        CHECK(ring && m && fabsf(cx(ring) - m->x) < 0.01f);
        CHECK(square && c && fabsf(cx(square) - c->x) < 0.01f);
        CHECK(find_text(&v, "v1") && find_text(&v, "main") && find_text(&v, "dev"));
    }
    ex_diagram_free(d);
    d = parse("---\nconfig:\n  gitGraph:\n    mainBranchName: 'trunk'\n---\ngitGraph TB:\ncommit id: \"A\"\ncommit id: \"B\"\n");
    v = view(d);
    CHECK(!ex_diagram_error(d) && find_text(&v, "trunk") && !find_text(&v, "main"));
    CHECK(find_text(&v, "A") && find_text(&v, "B") && find_text(&v, "B")->y > find_text(&v, "A")->y + 1.0f);   /* top to bottom */
    ex_diagram_free(d);
    CHECK(has_error("gitGraph\ncommit\ncheckout nope\n"));
    CHECK(has_error("gitGraph\ncommit\nbranch dev\nbranch dev\n"));
    CHECK(has_error("gitGraph\ncommit\nmerge main\n"));
    CHECK(has_error("gitGraph\ncommit\nbranch dev\ncheckout main\nmerge dev\n"));   /* nothing on dev */
    CHECK(no_error("gitGraph\ncommit id: \"x\"\nbranch dev\ncommit\ncherry-pick id: \"x\"\n"));      /* x is on main, picked onto dev */
    CHECK(has_error("gitGraph\ncommit id: \"x\"\ncherry-pick id: \"x\"\n"));                            /* on its own branch */
    CHECK(has_error("gitGraph\ncommit\ncherry-pick id: \"none\"\n"));
    {   /* ISSUES 140: a merge commit is picked from a parent named by parent:, and the label says so; without it, or with one that is not a parent, it is an error */
        const char *base = "gitGraph\ncommit id: \"ZERO\"\nbranch develop\ncommit id: \"A\"\ncheckout main\ncommit id: \"ONE\"\ncheckout develop\ncommit id: \"B\"\ncheckout main\nmerge develop id: \"MERGE\"\nbranch release\ncheckout release\ncommit id: \"R\"\n";
        char src[700];
        ExDiagram *g;
        snprintf(src, sizeof src, "%scherry-pick id: \"MERGE\" parent: \"B\"\n", base);
        g = parse(src);
        if (g) { View gv = view(g); CHECK(!ex_diagram_error(g) && find_text(&gv, "cherry-pick: MERGE | parent: B") != NULL); ex_diagram_free(g); }
        snprintf(src, sizeof src, "%scherry-pick id: \"MERGE\"\n", base);
        CHECK(has_error(src));
        snprintf(src, sizeof src, "%scherry-pick id: \"MERGE\" parent: \"A\"\n", base);
        CHECK(has_error(src));                                                          /* A is not a parent of the merge */
    }
    /* xy chart: bar heights follow the values, a line goes through its points, a horizontal chart grows to the right */
    d = parse("xychart\nx-axis [a, b, c]\ny-axis \"Y\" 0 --> 10\nbar [2, 4, 8]\nline [8, 4, 2]\n");
    v = view(d);
    CHECK(ex_diagram_kind(d) == EXD_XYCHART && !ex_diagram_error(d));
    {
        const ExDItem *bars[3];
        int nbar = 0;
        for (i = 0; i < v.n && nbar < 3; i++) if (v.it[i].kind == EXD_RECT && v.it[i].fill >= EXD_C_CAT && v.it[i].fill < EXD_C_CUSTOM) bars[nbar++] = &v.it[i];
        CHECK(nbar == 3);
        if (nbar == 3) { CHECK(fabsf(bars[1]->h - 2.0f * bars[0]->h) < 0.05f && fabsf(bars[2]->h - 4.0f * bars[0]->h) < 0.05f); CHECK(bars[0]->x < bars[1]->x && bars[1]->x < bars[2]->x); }
        CHECK(find_text(&v, "a") && find_text(&v, "10") && find_text(&v, "Y"));
    }
    ex_diagram_free(d);
    d = parse("xychart horizontal\nx-axis [a, b]\nbar [1, 3]\n");
    v = view(d);
    {
        const ExDItem *bars[2];
        int nbar = 0;
        for (i = 0; i < v.n && nbar < 2; i++) if (v.it[i].kind == EXD_RECT && v.it[i].fill >= EXD_C_CAT && v.it[i].fill < EXD_C_CUSTOM) bars[nbar++] = &v.it[i];
        CHECK(nbar == 2 && fabsf(bars[1]->w - 3.0f * bars[0]->w) < 0.05f && fabsf(bars[0]->x - bars[1]->x) < 0.01f && bars[1]->y > bars[0]->y);
        CHECK(nbar == 2 && find_text(&v, "a") && find_text(&v, "a")->x < bars[0]->x);   /* the category on the left */
    }
    ex_diagram_free(d);
    /* a line in a horizontal chart ends where the bars do; two bar series share a slot without overlapping */
    d = parse("xychart horizontal\nx-axis [a, b]\nbar [1, 3]\nline [1, 3]\n");
    v = view(d);
    {
        const ExDItem *bars[2], *ln = NULL;
        int nbar = 0;
        for (i = 0; i < v.n; i++) {
            if (nbar < 2 && v.it[i].kind == EXD_RECT && v.it[i].fill >= EXD_C_CAT && v.it[i].fill < EXD_C_CUSTOM) bars[nbar++] = &v.it[i];
            if (v.it[i].kind == EXD_LINE && v.it[i].npt == 2 && v.it[i].stroke >= EXD_C_CAT && v.it[i].stroke < EXD_C_CUSTOM) ln = &v.it[i];
        }
        CHECK(nbar == 2 && ln);
        if (nbar == 2 && ln) {
            int k;
            for (k = 0; k < 2; k++) {
                float px = v.pts[ln->pt0 + 2 * k], py = v.pts[ln->pt0 + 2 * k + 1];
                CHECK(fabsf(px - (bars[k]->x + bars[k]->w)) < 0.05f && fabsf(py - (bars[k]->y + bars[k]->h / 2)) < 0.05f);
            }
        }
    }
    ex_diagram_free(d);
    d = parse("xychart\nx-axis [a]\nbar [2]\nbar [3]\n");
    v = view(d);
    {
        const ExDItem *bars[2];
        int nbar = 0;
        for (i = 0; i < v.n && nbar < 2; i++) if (v.it[i].kind == EXD_RECT && v.it[i].fill >= EXD_C_CAT && v.it[i].fill < EXD_C_CUSTOM) bars[nbar++] = &v.it[i];
        CHECK(nbar == 2 && bars[0]->x + bars[0]->w <= bars[1]->x + 0.01f);
        if (nbar == 2) {
            ExDiagram *one = parse("xychart\nx-axis [a]\nbar [2]\n");
            View w = view(one);
            size_t j;
            for (j = 0; j < w.n; j++) if (w.it[j].kind == EXD_RECT && w.it[j].fill >= EXD_C_CAT && w.it[j].fill < EXD_C_CUSTOM) break;
            CHECK(j < w.n && fabsf(bars[0]->w + bars[1]->w - w.it[j].w) < 0.05f);   /* two series share the room one has */
            ex_diagram_free(one);
        }
    }
    ex_diagram_free(d);
    CHECK(has_error("xychart\nx-axis [a]\n"));
    CHECK(has_error("xychart\nbar [1, x]\n"));
    CHECK(no_error("xychart-beta\nline [25 \"Launch\", 45]\n"));
    d = parse("xychart\nline [25 \"Launch\", 45]\n");
    v = view(d);
    CHECK(find_text(&v, "Launch") != NULL);
    ex_diagram_free(d);
}

static const ExDItem *band_between(const View *v, const ExDItem *a, const ExDItem *b) {   /* the sankey band from box a to box b */
    size_t i;
    for (i = 0; i < v->n; i++) {
        const ExDItem *l = &v->it[i];
        float x0, y0, x1, y1;
        if (l->kind != EXD_BAND) continue;
        x0 = v->pts[l->pt0]; y0 = v->pts[l->pt0 + 1]; x1 = v->pts[l->pt0 + 2 * (l->npt - 1)]; y1 = v->pts[l->pt0 + 2 * (l->npt - 1) + 1];
        if (fabsf(x0 - (a->x + a->w)) < 0.01f && y0 >= a->y - 0.01f && y0 <= a->y + a->h + 0.01f && fabsf(x1 - b->x) < 0.01f && y1 >= b->y - 0.01f && y1 <= b->y + b->h + 0.01f) return l;
    }
    return NULL;
}

/* the colored box (a sankey node) beside a label */
static const ExDItem *sankey_node(const View *v, const char *label) {
    const ExDItem *t = find_text(v, label);
    size_t i;
    const ExDItem *best = NULL;
    float bd = 1e9f;
    if (!t) return NULL;
    for (i = 0; i < v->n; i++) {
        const ExDItem *b = &v->it[i];
        float dx;
        if (b->kind != EXD_RECT || b->fill < EXD_C_CAT || b->fill >= EXD_C_CUSTOM) continue;
        if (t->y < b->y - 1.0f || t->y > b->y + b->h + 1.0f) continue;
        dx = t->align == 1 ? t->x - (b->x + b->w) : b->x - t->x;
        if (dx > 0 && dx < bd) { bd = dx; best = b; }
    }
    return best;
}

static void test_req_sankey_packet_kanban(void) {
    ExDiagram *d;
    View v;
    size_t i;
    test_golden("req1"); test_golden("sankey1"); test_golden("packet1"); test_golden("kanban1");
    /* requirement: the kind above the name, the fields as Mermaid writes them, contains with a circled plus at the container, the others dashed
     * arrows to the target with their kind, `<-` turned round */
    d = parse("requirementDiagram\nrequirement a {\nid: 1\ntext: \"the **text**\"\nrisk: HIGH\nverifymethod: test\n}\nfunctionalRequirement b {\nid: 2\n}\nelement e {\ntype: simulation\ndocref: x/y\n}\na - contains -> b\ne - satisfies -> b\na <- copies - e\nstyle e fill:#ffaa00\n");
    v = view(d);
    CHECK(ex_diagram_kind(d) == EXD_REQUIREMENT && !ex_diagram_error(d));
    CHECK(find_text(&v, "\xC2\xABRequirement\xC2\xBB") && find_text(&v, "\xC2\xAB" "Functional Requirement\xC2\xBB") && find_text(&v, "\xC2\xAB" "Element\xC2\xBB"));
    CHECK(find_text(&v, "Risk: High") && find_text(&v, "Verification: Test") && find_text(&v, "Text: the text") && find_text(&v, "Doc Ref: x/y") && find_text(&v, "Type: simulation"));
    CHECK(find_text(&v, "\xC2\xAB" "contains\xC2\xBB") && find_text(&v, "\xC2\xAB" "satisfies\xC2\xBB") && find_text(&v, "\xC2\xAB" "copies\xC2\xBB"));
    {
        const ExDItem *a = node_box(&v, "a"), *b = node_box(&v, "b"), *e = NULL;
        int contains = 0, sat = 0, copies = 0;
        for (i = 0; i < v.n; i++) if (v.it[i].kind == EXD_RECT && v.it[i].fill >= EXD_C_CUSTOM) e = &v.it[i];
        CHECK(a && b && e);
        for (i = 0; i < v.n && a && b && e; i++) {
            const ExDItem *l = &v.it[i];
            float sx, sy, ex, ey;
            if (l->kind != EXD_LINE || l->npt < 2) continue;
            sx = v.pts[l->pt0]; sy = v.pts[l->pt0 + 1]; ex = v.pts[l->pt0 + 2 * (l->npt - 1)]; ey = v.pts[l->pt0 + 2 * (l->npt - 1) + 1];
            if (l->head_start == EXD_H_CIRCLE_PLUS && l->dash == 0 && inside(a, sx, sy, 0.1f) && inside(b, ex, ey, 0.1f)) contains++;
            if (l->head_end == EXD_H_ARROW && l->dash == 1 && inside(e, sx, sy, 0.1f) && inside(b, ex, ey, 0.1f)) sat++;
            if (l->head_end == EXD_H_ARROW && l->dash == 1 && inside(e, sx, sy, 0.1f) && inside(a, ex, ey, 0.1f)) copies++;
        }
        CHECK(contains == 1 && sat == 1 && copies == 1);
    }
    ex_diagram_free(d);
    CHECK(has_error("requirementDiagram\nrequirement a {\nrisk: huge\n}\n"));
    CHECK(has_error("requirementDiagram\nrequirement a {\nverifymethod: guess\n}\n"));
    CHECK(has_error("requirementDiagram\nelement a {\n}\nelement b {\n}\na - likes -> b\n"));
    CHECK(has_error("requirementDiagram\nrequirement a {\nid: 1\n"));
    CHECK(has_error("requirementDiagram\nelement a {\n}\nelement a {\n}\n"));
    CHECK(no_error("requirementDiagram\ndirection LR\nREQUIREMENT a { id: 1 }\nElement b {\nTYPE: x\n}\nb - SATISFIES -> a\n"));
    /* sankey: columns by the longest path, sinks in the last; a node as tall as its flow; a band as thick as its value, from the source's right side
     * to the target's left side; quoted fields with "" */
    d = parse("sankey\nA,B,10\nA,\"C, \"\"q\"\"\",30\nB,D,10\nE,D,5\n");
    v = view(d);
    CHECK(ex_diagram_kind(d) == EXD_SANKEY && !ex_diagram_error(d));
    {
        const ExDItem *a = sankey_node(&v, "A\n40"), *b = sankey_node(&v, "B\n10"), *c = sankey_node(&v, "C, \"q\"\n30"), *dd = sankey_node(&v, "D\n15"), *e = sankey_node(&v, "E\n5");
        CHECK(a && b && c && dd && e);
        if (a && b && c && dd && e) {
            const ExDItem *ab = band_between(&v, a, b), *ac = band_between(&v, a, c), *bd = band_between(&v, b, dd);
            CHECK(a->x < b->x && b->x < dd->x && fabsf(c->x - dd->x) < 0.01f && fabsf(e->x - a->x) < 0.01f);   /* C and D are sinks: last column; E is a source: first */
            CHECK(fabsf(a->h - 4.0f * b->h) < 0.02f && fabsf(c->h - 3.0f * b->h) < 0.02f && fabsf(dd->h - 1.5f * b->h) < 0.02f);
            CHECK(ab && ac && bd && fabsf(ac->h - 3.0f * ab->h) < 0.02f && fabsf(ab->h - b->h) < 0.02f);
        }
    }
    ex_diagram_free(d);
    d = parse("---\nconfig:\n  sankey:\n    showValues: false\n---\nsankey-beta\nA,B,1.5\n");
    v = view(d);
    CHECK(!ex_diagram_error(d) && find_text(&v, "A") && find_text(&v, "B") && count_kind(&v, EXD_BAND) == 1);
    ex_diagram_free(d);
    d = parse("sankey\nX,Y,10\nY,Z,4\n");   /* Y takes in more than it gives: as tall as its inflow; the thick band fits inside the drawing */
    v = view(d);
    {
        const ExDItem *x = sankey_node(&v, "X\n10"), *y = sankey_node(&v, "Y\n10");
        CHECK(x && y && fabsf(x->h - y->h) < 0.02f);
        for (i = 0; i < v.n; i++) if (v.it[i].kind == EXD_BAND) { uint32_t k; for (k = 0; k < v.it[i].npt; k++) CHECK(v.pts[v.it[i].pt0 + 2 * k + 1] - v.it[i].h / 2.0f >= -0.01f); }
    }
    ex_diagram_free(d);
    CHECK(has_error("sankey\nA,B,10\nB,A,5\n"));          /* a circle */
    CHECK(has_error("sankey\nA,B,ten\n"));
    CHECK(has_error("sankey\nA,B\n"));
    CHECK(has_error("sankey\n\"A,B,1\n"));
    CHECK(has_error("sankey\n"));
    /* packet: fields in rows of 32 bits, a field across a row's end in two pieces, + continues, the bit numbers above */
    d = parse("packet-beta\ntitle Head\n0-15: \"Port\"\n+24: \"Long\"\n40: \"Flag\"\n");
    v = view(d);
    CHECK(ex_diagram_kind(d) == EXD_PACKET && !ex_diagram_error(d));
    {
        const ExDItem *port = node_box(&v, "Port"), *flag = node_box(&v, "Flag");
        int pieces = count_texts(&v, "Long");
        CHECK(port && flag && pieces == 2 && find_text(&v, "Head"));
        CHECK(port && flag && fabsf(port->w - 16.0f * (flag->w + 0.1f) + 0.1f) < 0.02f && flag->y > port->y + 1.0f);   /* 16 bits wide; Flag on row 2 */
        CHECK(find_text(&v, "0") && find_text(&v, "15") && find_text(&v, "31") && find_text(&v, "32") && find_text(&v, "39") && find_text(&v, "40"));
    }
    ex_diagram_free(d);
    d = parse("---\nconfig:\n  packet:\n    showBits: false\n    bitsPerRow: 8\n---\npacket\n0-11: \"A\"\n");
    v = view(d);
    CHECK(!ex_diagram_error(d) && count_texts(&v, "A") == 2 && !find_text(&v, "0") && !find_text(&v, "11"));
    ex_diagram_free(d);
    CHECK(has_error("packet\n0-7: \"A\"\n9-10: \"B\"\n"));   /* a gap */
    CHECK(has_error("packet\n4-2: \"A\"\n"));
    CHECK(has_error("packet\n0-3: A\n"));
    CHECK(has_error("packet\n"));
    /* kanban: columns side by side, cards under their column, the ticket and the person, a link from the ticket, a bar for the priority */
    d = parse("---\nconfig:\n  kanban:\n    ticketBaseUrl: 'https://t.example/browse/#TICKET#'\n---\nkanban\n  todo[To do]\n    a[First card]@{ ticket: T-1, assigned: 'kim', priority: 'Very High' }\n    [Second]\n  Done\n    c[Third]\n");
    v = view(d);
    CHECK(ex_diagram_kind(d) == EXD_KANBAN && !ex_diagram_error(d));
    {
        const ExDItem *todo = find_text(&v, "To do"), *done = find_text(&v, "Done"), *c1 = node_box(&v, "First card"), *c2 = node_box(&v, "Second"), *c3 = node_box(&v, "Third");
        float x, y, w, h;
        const char *target = NULL;
        int ext = 0, bar = 0;
        CHECK(todo && done && c1 && c2 && c3 && todo->x < done->x && c1->y < c2->y && fabsf(c1->x - c2->x) < 0.01f && c3->x > c2->x + c2->w);
        CHECK(find_text(&v, "T-1") && find_text(&v, "kim"));
        CHECK(ex_diagram_link_count(d) == 1 && ex_diagram_link(d, 0, &x, &y, &w, &h, &target, &ext) && ext && target && !strcmp(target, "https://t.example/browse/T-1"));
        for (i = 0; i < v.n; i++) if (v.it[i].kind == EXD_RECT && v.it[i].fill >= EXD_C_CAT && v.it[i].fill < EXD_C_CUSTOM && c1 && inside(c1, cx(&v.it[i]), cy(&v.it[i]), 0)) bar++;
        CHECK(bar == 1);
    }
    ex_diagram_free(d);
    CHECK(has_error("kanban\n  a[x]\n    b[y]@{ ticket: 1\n"));
}

static const ExDItem *nth_kind(const View *v, int kind, int n) { size_t i; for (i = 0; i < v->n; i++) if (v->it[i].kind == kind && n-- == 0) return &v->it[i]; return NULL; }

static void test_block_radar(void) {
    ExDiagram *d;
    View v;
    size_t i;
    test_golden("block1"); test_golden("block2"); test_golden("radar1"); test_golden("radar2");
    /* block: a grid of `columns`, spans, spaces, a group with its frame and its own columns */
    d = parse("block-beta\ncolumns 3\na b:2\nc space d\nblock:g:3\n  columns 1\n  x y\nend\n");
    v = view(d);
    CHECK(ex_diagram_kind(d) == EXD_BLOCK && !ex_diagram_error(d));
    {
        const ExDItem *a = node_box(&v, "a"), *b = node_box(&v, "b"), *c = node_box(&v, "c"), *dd = node_box(&v, "d"), *x = node_box(&v, "x"), *y = node_box(&v, "y"), *g = NULL;
        CHECK(a && b && c && dd && x && y);
        for (i = 0; i < v.n; i++) if (v.it[i].kind == EXD_RECT && v.it[i].fill == EXD_C_PANEL) g = &v.it[i];
        if (a && b && c && dd && x && y && g) {
            CHECK(fabsf(a->y - b->y) < 0.01f && b->x > a->x + a->w && fabsf(b->w - (2.0f * a->w + 0.8f)) < 0.05f);        /* b spans two columns */
            CHECK(c->y > a->y + a->h && fabsf(c->x - a->x) < 0.01f && fabsf(dd->x - (b->x + b->w - a->w)) < 0.05f);       /* the space keeps the middle cell empty */
            CHECK(inside(g, x->x, x->y, 0) && inside(g, y->x + y->w, y->y + y->h, 0) && y->y > x->y + x->h && fabsf(x->x - y->x) < 0.01f);   /* one column in g */
            CHECK(fabsf(g->w - (3.0f * a->w + 1.6f)) < 0.05f && g->y > c->y + c->h);
        }
    }
    ex_diagram_free(d);
    /* block arrows point where they are told; links run between the outlines with their text; styles */
    d = parse("block\nl<[\"L\"]>(left) u<[\"U\"]>(up)\na space b\na -- \"go\" --> b\nstyle b fill:#336699\n");
    v = view(d);
    CHECK(!ex_diagram_error(d));
    {
        const ExDItem *l = nth_kind(&v, EXD_BLOCK_ARROW, 0), *u = nth_kind(&v, EXD_BLOCK_ARROW, 1), *a = node_box(&v, "a"), *b = NULL, *ln = nth_kind(&v, EXD_LINE, 0);
        float p[20];
        int n, k, tip;
        for (i = 0; i < v.n; i++) if (v.it[i].kind == EXD_RECT && v.it[i].fill >= EXD_C_CUSTOM) b = &v.it[i];
        CHECK(l && u && a && b && ln && find_text(&v, "go") && find_text(&v, "L") && find_text(&v, "U"));
        if (l) { n = ex_diagram_arrow_outline(l, p); for (tip = 0, k = 1; k < n; k++) if (p[2 * k] < p[2 * tip]) tip = k; CHECK(fabsf(p[2 * tip + 1] - cy(l)) < 0.01f && fabsf(p[2 * tip] - l->x) < 0.01f); }
        if (u) { n = ex_diagram_arrow_outline(u, p); for (tip = 0, k = 1; k < n; k++) if (p[2 * k + 1] < p[2 * tip + 1]) tip = k; CHECK(fabsf(p[2 * tip] - cx(u)) < 0.01f && fabsf(p[2 * tip + 1] - u->y) < 0.01f); }
        if (a && b && ln) {
            CHECK(ln->head_end == EXD_H_ARROW && fabsf(v.pts[ln->pt0] - (a->x + a->w)) < 0.05f && fabsf(v.pts[ln->pt0 + 2] - b->x) < 0.05f);
        }
    }
    ex_diagram_free(d);
    CHECK(has_error("block\na[\"x\"\n"));
    CHECK(has_error("block\nend\n"));
    CHECK(has_error("block\nblock:g\na\n"));
    CHECK(has_error("block\na<[\"x\"]>(sideways)\n"));
    CHECK(has_error("block\ncolumns lots\na\n"));
    /* radar: one axis per name clockwise from the top, a ring per tick, curves through their values (max on the outer ring), keyed values */
    d = parse("radar-beta\ntitle T\naxis a[\"Alpha\"], b, c\naxis e\ncurve one[\"One\"]{10, 5, 5, 5}\ncurve two{ e: 2, a: 5, b: 1, c: 1 }\nmax 10\nticks 4\n");
    v = view(d);
    CHECK(ex_diagram_kind(d) == EXD_RADAR && !ex_diagram_error(d));
    CHECK(find_text(&v, "Alpha") && find_text(&v, "b") && find_text(&v, "e") && find_text(&v, "One") && find_text(&v, "two") && find_text(&v, "T"));
    CHECK(count_kind(&v, EXD_ELLIPSE) == 4 && count_kind(&v, EXD_AREA) == 2);
    {   /* the rings at 2.5, 5, 7.5 and 10 em */
        float sum = 0, big = 0;
        for (i = 0; i < v.n; i++) if (v.it[i].kind == EXD_ELLIPSE) { sum += v.it[i].w / 2.0f; if (v.it[i].w > big) big = v.it[i].w; }
        CHECK(fabsf(big - 20.0f) < 0.01f && fabsf(sum - 25.0f) < 0.05f);
    }
    {
        const ExDItem *one = nth_kind(&v, EXD_AREA, 0), *two = nth_kind(&v, EXD_AREA, 1), *alpha = find_text(&v, "Alpha"), *ee = find_text(&v, "e");
        if (one && two && alpha && ee) {
            CHECK(fabsf(v.pts[one->pt0] - one->x) < 0.01f && fabsf(v.pts[one->pt0 + 1] - (one->y - 10.0f)) < 0.01f);   /* 10 of 10: the outer ring, straight up */
            CHECK(fabsf(v.pts[two->pt0 + 1] - (two->y - 5.0f)) < 0.01f);                                                  /* `a: 5` read by its name */
            CHECK(alpha->y < one->y - 10.0f && ee->x < one->x - 10.0f);                                                     /* the first axis on top, the fourth on the left */
        }
    }
    ex_diagram_free(d);
    {   /* the config (ISSUES 140): axisLabelFactor puts the names of the axes at that many radii, curveTension makes the curves rounder or straighter */
        float p_def = 0, p_flat = 0;
        d = parse("---\nconfig:\n  radar:\n    axisScaleFactor: 1.5\n    axisLabelFactor: 1.8\n---\nradar-beta\naxis a[\"Alpha\"], b, c\ncurve one{10, 10, 10}\nmax 10\n");
        v = view(d);
        CHECK(!ex_diagram_error(d));
        {
            const ExDItem *one = nth_kind(&v, EXD_AREA, 0), *alpha = find_text(&v, "Alpha");
            CHECK(one && alpha && alpha->y < one->y - 17.5f && alpha->y > one->y - 18.5f);              /* 1.8 times the radius of 10 em */
        }
        ex_diagram_free(d);
        d = parse("radar-beta\naxis a, b, c, e\ncurve one{10, 3, 10, 3}\nmax 10\n");
        v = view(d);
        { const ExDItem *one = nth_kind(&v, EXD_AREA, 0); if (one && one->npt > 2) p_def = v.pts[one->pt0 + 2]; }
        ex_diagram_free(d);
        d = parse("%%{init: {'radar': {'curveTension': 0}}}%%\nradar-beta\naxis a, b, c, e\ncurve one{10, 3, 10, 3}\nmax 10\n");
        v = view(d);
        CHECK(!ex_diagram_error(d));
        { const ExDItem *one = nth_kind(&v, EXD_AREA, 0); if (one && one->npt > 2) p_flat = v.pts[one->pt0 + 2]; }
        CHECK(fabsf(p_def - p_flat) > 0.01f);
        ex_diagram_free(d);
    }
    d = parse("radar-beta\naxis a, b, c\ncurve x{1, 2, 3}\ngraticule polygon\nshowLegend false\n");
    v = view(d);
    CHECK(!ex_diagram_error(d) && count_kind(&v, EXD_ELLIPSE) == 0 && !find_text(&v, "x"));
    ex_diagram_free(d);
    CHECK(has_error("radar-beta\naxis a, b\ncurve x{1, 2}\n"));
    CHECK(has_error("radar-beta\naxis a, b, c\ncurve x{1, 2}\n"));
    CHECK(has_error("radar-beta\naxis a, b, c\ncurve x{1, 2, z}\n"));
    CHECK(has_error("radar-beta\naxis a, b, c\ncurve x{ q: 1 }\n"));
    CHECK(has_error("radar-beta\naxis a, b, c\nmax lots\n"));
}

/* the box under a text (the last shape before it that holds its anchor) */
static const ExDItem *box_of(const View *v, const ExDItem *t) {
    const ExDItem *best = NULL;
    size_t i;
    for (i = 0; i < v->n && &v->it[i] != t; i++) if (is_shape(&v->it[i]) && v->it[i].fill != EXD_C_NONE && inside(&v->it[i], t->x, t->y, 0)) best = &v->it[i];
    return best;
}

static void test_treemap(void) {
    ExDiagram *d;
    View v;
    size_t i;
    test_golden("treemap1"); test_golden("treemap2");
    /* areas follow the values; a section holds its children and shows their sum; leaves take the color of their top section; classes */
    d = parse("treemap-beta\n\"Top\"\n    \"A\": 10\n    \"B\": 30\n    \"Inner\":::hot\n        \"C\": 20\n\"Other\"\n    \"D\": 40\n    \"Z\": 0\nclassDef hot fill:#ff0000\n");
    v = view(d);
    CHECK(ex_diagram_kind(d) == EXD_TREEMAP && !ex_diagram_error(d));
    {
        const ExDItem *a = box_of(&v, find_text(&v, "A")), *b = box_of(&v, find_text(&v, "B")), *c = box_of(&v, find_text(&v, "C")), *dd = box_of(&v, find_text(&v, "D"));
        const ExDItem *top = box_of(&v, find_text(&v, "Top  60")), *inner = box_of(&v, find_text(&v, "Inner  20")), *other = box_of(&v, find_text(&v, "Other  40"));
        CHECK(a && b && c && dd && top && inner && other);
        if (a && b && c && dd && top && inner && other) {
            float ra = a->w * a->h, rb = b->w * b->h;
            CHECK(fabsf(rb / ra - 3.0f) < 0.06f);
            CHECK(fabsf((top->w * top->h) / (other->w * other->h) - 1.5f) < 0.06f);
            CHECK(inside(top, a->x + 0.01f, a->y + 0.01f, 0) && inside(top, b->x + b->w - 0.01f, b->y + b->h - 0.01f, 0) && inside(inner, c->x + 0.01f, c->y + 0.01f, 0));
            CHECK(inside(top, inner->x + 0.01f, inner->y + 0.01f, 0) && !inside(top, dd->x + 0.01f, dd->y + 0.01f, 0));
            CHECK(a->fill == b->fill && a->fill == c->fill && a->fill != dd->fill && a->fill >= EXD_C_CAT && dd->fill >= EXD_C_CAT);
            CHECK(inner->fill >= EXD_C_CUSTOM);
        }
        CHECK(find_text(&v, "10") && find_text(&v, "30") && !find_text(&v, "Z"));
    }
    ex_diagram_free(d);
    /* squarified: six equal leaves are cut into near squares, not six thin strips */
    d = parse("treemap\n\"S\"\n  \"a\": 1\n  \"b\": 1\n  \"c\": 1\n  \"d\": 1\n  \"e\": 1\n  \"f\": 1\n");
    v = view(d);
    CHECK(!ex_diagram_error(d));
    {
        int leaves = 0;
        float worst = 0;
        for (i = 0; i < v.n; i++) if (v.it[i].kind == EXD_RECT && v.it[i].fill >= EXD_C_CAT && v.it[i].fill < EXD_C_CUSTOM && v.it[i].h > 0) {
            float r = v.it[i].w > v.it[i].h ? v.it[i].w / v.it[i].h : v.it[i].h / v.it[i].w;
            if (r > worst) worst = r;
            leaves++;
        }
        CHECK(leaves == 6 && worst < 2.0f);
    }
    ex_diagram_free(d);
    /* valueFormat: d3-format's thousands, currency, fixed and percent forms; the default groups thousands */
    d = parse("---\nconfig:\n  treemap:\n    valueFormat: '$0,0'\n---\ntreemap-beta\n\"S\"\n  \"x\": 1234567\n");
    v = view(d);
    CHECK(find_text(&v, "$1,234,567") != NULL);
    ex_diagram_free(d);
    d = parse("---\nconfig:\n  treemap:\n    valueFormat: '.1%'\n---\ntreemap-beta\n\"S\"\n  \"x\": 0.25\n");
    v = view(d);
    CHECK(find_text(&v, "25.0%") != NULL);
    ex_diagram_free(d);
    d = parse("---\nconfig:\n  treemap:\n    valueFormat: ',.2f'\n---\ntreemap-beta\n\"S\"\n  \"x\": 1234.5\n");
    v = view(d);
    CHECK(find_text(&v, "1,234.50") != NULL);
    ex_diagram_free(d);
    d = parse("treemap-beta\n\"S\"\n  \"x\": 1234.5\n  \"y\": 999\n");
    v = view(d);
    CHECK(find_text(&v, "1,234.5") && find_text(&v, "999"));
    ex_diagram_free(d);
    CHECK(has_error("treemap-beta\n\"A\": 1\n  \"B\": 2\n"));
    CHECK(has_error("treemap-beta\nA: 1\n"));
    CHECK(has_error("treemap-beta\n\"A\": many\n"));
    CHECK(has_error("treemap-beta\n\"A\n"));
    CHECK(has_error("treemap-beta\n"));
    CHECK(no_error("treemap-beta\ntitle Money\n\"A\": 1\n"));
}

static void test_c4_architecture(void) {
    ExDiagram *d;
    View v;
    size_t i;
    test_golden("c4_1"); test_golden("c4_2"); test_golden("arch1"); test_golden("arch2");
    /* C4: kinds in guillemets, names, technology in brackets; a boundary frames what it holds; rows of four; relationships and their styles */
    d = parse("C4Container\ntitle Shop\nPerson(u, \"User\", \"Buys things\")\nSystem_Ext(pay, Payments)\nContainer_Boundary(b, \"Shop\") {\n  Container(web, \"Web\", \"Go\", \"Serves pages\")\n  ContainerDb(db, \"DB\", \"SQL\")\n}\n"
              "System(s1, \"S1\")\nSystem(s2, \"S2\")\nSystem(s3, \"S3\")\nRel(u, web, \"Uses\", \"HTTPS\")\nRel_Back(db, web, \"Reads\")\nBiRel(u, pay, \"Pays\")\n"
              "UpdateElementStyle(s1, $bgColor=\"#884400\")\nUpdateRelStyle(u, web, $lineColor=\"#00aa00\")\n");
    v = view(d);
    CHECK(ex_diagram_kind(d) == EXD_C4 && !ex_diagram_error(d));
    CHECK(find_text(&v, "\xC2\xABperson\xC2\xBB") && find_text(&v, "\xC2\xAB" "external_system\xC2\xBB") && find_text(&v, "\xC2\xAB" "container\xC2\xBB"));
    CHECK(find_text(&v, "User") && find_text(&v, "Buys things") && find_text(&v, "[Go]") && find_text(&v, "Serves pages") && find_text(&v, "Shop") && find_text(&v, "Uses\n[HTTPS]"));
    {
        const ExDItem *u = box_of(&v, find_text(&v, "User")), *pay = box_of(&v, find_text(&v, "Payments")), *web = box_of(&v, find_text(&v, "Web")), *db = box_of(&v, find_text(&v, "DB"));
        const ExDItem *s1 = box_of(&v, find_text(&v, "S1")), *s2 = box_of(&v, find_text(&v, "S2")), *s3 = box_of(&v, find_text(&v, "S3")), *frame = NULL;
        int uses = 0, reads = 0, pays = 0;
        for (i = 0; i < v.n; i++) if (v.it[i].kind == EXD_RECT && v.it[i].fill == EXD_C_NONE && v.it[i].dash == 1) frame = &v.it[i];
        CHECK(u && pay && web && db && s1 && s2 && s3 && frame);
        if (u && pay && web && db && s1 && s2 && s3 && frame) {
            CHECK(db->kind == EXD_CYLINDER && pay->fill == EXD_C_MUTED && s1->fill >= EXD_C_CUSTOM);
            CHECK(inside(frame, web->x, web->y, 0) && inside(frame, db->x + db->w, db->y + db->h, 0) && !inside(frame, u->x, u->y, 0));
            CHECK(fabsf(u->y - s2->y) < 0.01f && s3->y > s2->y + s2->h && frame->y > s3->y);   /* four in a row: u, pay, s1, s2; then s3; then the boundary */
            for (i = 0; i < v.n; i++) {
                const ExDItem *l = &v.it[i];
                float sx, sy, ex, ey;
                if (l->kind != EXD_LINE || l->npt != 2) continue;
                sx = v.pts[l->pt0]; sy = v.pts[l->pt0 + 1]; ex = v.pts[l->pt0 + 2]; ey = v.pts[l->pt0 + 3];
                if (inside(u, sx, sy, 0.05f) && inside(web, ex, ey, 0.05f) && l->head_end == EXD_H_ARROW && !l->head_start && l->stroke >= EXD_C_CUSTOM) uses++;
                if (inside(db, sx, sy, 0.05f) && inside(web, ex, ey, 0.05f) && l->head_start == EXD_H_ARROW && !l->head_end) reads++;
                if (inside(u, sx, sy, 0.05f) && inside(pay, ex, ey, 0.05f) && l->head_start == EXD_H_ARROW && l->head_end == EXD_H_ARROW) pays++;
            }
            CHECK(uses == 1 && reads == 1 && pays == 1);
        }
    }
    ex_diagram_free(d);
    d = parse("C4Context\nUpdateLayoutConfig($c4ShapeInRow=\"2\")\nSystem(a, A)\nSystem(b, B)\nSystem(c, C)\n");
    v = view(d);
    { const ExDItem *a = box_of(&v, find_text(&v, "A")), *b = box_of(&v, find_text(&v, "B")), *c = box_of(&v, find_text(&v, "C")); CHECK(a && b && c && fabsf(a->y - b->y) < 0.01f && c->y > a->y + a->h && fabsf(c->x - a->x) < 0.01f); }
    ex_diagram_free(d);
    CHECK(has_error("C4Context\nSystem(a, A)\nRel(a, b, \"x\")\n"));
    CHECK(has_error("C4Context\nBoundary(b, B) {\nSystem(a, A)\n"));
    CHECK(has_error("C4Context\n}\n"));
    CHECK(has_error("C4Context\nSystem(a, A)\nSystem(a, B)\n"));
    CHECK(has_error("C4Context\nSpaceship(a, A)\n"));
    CHECK(has_error("C4Context\nSystem(a, \"A)\n"));
    /* architecture: the sides place the services; a link leaves by its side (under the title at the bottom); groups frame their services; align */
    d = parse("architecture-beta\ngroup g(cloud)[Group]\nservice a(server)[A] in g\nservice b(database)[B] in g\nservice c(disk)[C]\nservice e(internet)[E]\njunction j\n"
              "a:R -- L:b\na:B --> T:c\nc:R -[note]- L:j\nj:R <-- L:e\nalign row c e\n");
    v = view(d);
    CHECK(ex_diagram_kind(d) == EXD_ARCHITECTURE && !ex_diagram_error(d));
    {
        const ExDItem *ta = find_text(&v, "A"), *tc = find_text(&v, "C"), *a = NULL, *b = NULL, *c = NULL, *e = NULL, *frame = NULL, *jn = NULL;
        int down = 0, back = 0;
        for (i = 0; i < v.n; i++) {
            const ExDItem *it = &v.it[i];
            if (it->kind == EXD_SUBROUTINE) a = it;
            if (it->kind == EXD_CYLINDER) b = it;
            if (it->kind == EXD_DOUBLE_CIRCLE) c = it;
            if (it->kind == EXD_ELLIPSE && it->w > 2.0f) e = it;
            if (it->kind == EXD_ELLIPSE && it->w < 1.0f) jn = it;
            if (it->kind == EXD_RECT && it->dash == 1) frame = it;
        }
        CHECK(ta && tc && a && b && c && e && jn && frame && find_text(&v, "Group") && find_text(&v, "note"));
        if (ta && a && b && c && e && jn && frame) {
            CHECK(fabsf(cy(a) - cy(b)) < 0.01f && b->x > a->x + a->w && fabsf(cx(c) - cx(a)) < 0.01f && c->y > a->y + a->h);
            CHECK(inside(frame, a->x, a->y, 0) && inside(frame, b->x + b->w, b->y + b->h, 0) && !inside(frame, cx(c), cy(c), 0));
            CHECK(fabsf(cy(e) - cy(c)) < 0.01f && e->x > jn->x && jn->x > c->x);   /* aligned in a row: c, the junction, e */
            for (i = 0; i < v.n; i++) {
                const ExDItem *l = &v.it[i];
                if (l->kind != EXD_LINE) continue;
                if (l->head_end == EXD_H_ARROW && fabsf(v.pts[l->pt0] - cx(a)) < 0.01f && v.pts[l->pt0 + 1] > ta->y && fabsf(v.pts[l->pt0 + 2 * (l->npt - 1) + 1] - c->y) < 0.01f) down++;
                if (l->head_start == EXD_H_ARROW && !l->head_end) back++;
            }
            CHECK(down == 1 && back == 1);
        }
    }
    ex_diagram_free(d);
    d = parse("architecture-beta\nservice a(server)[A]\nservice b(database)[B]\nservice c(disk)[C]\nb:L -- R:a\na:B -- T:c\nalign row b c\n");   /* b's left side faces a: b is on the right */
    v = view(d);
    {
        const ExDItem *a = nth_kind(&v, EXD_SUBROUTINE, 0), *b = nth_kind(&v, EXD_CYLINDER, 0), *c = nth_kind(&v, EXD_DOUBLE_CIRCLE, 0);
        CHECK(!ex_diagram_error(d) && a && b && c);
        if (a && b && c) CHECK(b->x > a->x + a->w && fabsf(cy(c) - cy(b)) < 0.01f && c->x > b->x);   /* align row puts c beside b instead of under a */
    }
    ex_diagram_free(d);
    CHECK(has_error("architecture-beta\nservice a(server)[A]\na:R -- L:b\n"));
    CHECK(has_error("architecture-beta\nservice a(server)[A]\nservice b(server)[B]\na -- b\n"));
    CHECK(has_error("architecture-beta\nservice a(server)[A] in nowhere\n"));
    CHECK(has_error("architecture-beta\nservice a(server)[A]\nservice a(server)[B]\n"));
    CHECK(has_error("architecture-beta\nservice a(server)[A]\nservice b(server)[B]\na{group}:R -- L:b\n"));
    CHECK(no_error("architecture-beta\ngroup g(cloud)[G]\nservice a(logos:aws-s3)[S3] in g\nservice b(server)[B]\na{group}:R --> L:b\n"));
}

static void test_more(void) {
    {   /* ISSUES 67: a label wholly in <b>, <strong>, <i>, <em> (or a Markdown string in ** or *) is drawn in that style, without the tags */
        ExDiagram *g = parse("flowchart LR\nA[\"<b>Bold</b>\"] --> B[\"<i>Leaning</i>\"]\nB --> C[\"<strong><em>Both</em></strong>\"]\nC -->|<b>edge</b>| D[\"`**md bold**`\"]\nD --> E[\"<b>part</b> plain\"]\nE --> F[\"<b>x</b> and <b>y</b>\"]");
        View gv = view(g);
        const ExDItem *a = find_text(&gv, "Bold"), *b = find_text(&gv, "Leaning"), *c = find_text(&gv, "Both"), *e = find_text(&gv, "edge"), *d = find_text(&gv, "md bold"), *p = find_text(&gv, "part plain"), *x = find_text(&gv, "x and y");
        CHECK(!ex_diagram_error(g) && a && b && c && e && d && p && x);
        CHECK(a && (a->bold & EXD_TEXT_BOLD) && !(a->bold & EXD_TEXT_ITALIC));
        CHECK(b && (b->bold & EXD_TEXT_ITALIC) && !(b->bold & EXD_TEXT_BOLD));
        CHECK(c && (c->bold & EXD_TEXT_BOLD) && (c->bold & EXD_TEXT_ITALIC));
        CHECK(e && (e->bold & EXD_TEXT_BOLD) && d && (d->bold & EXD_TEXT_BOLD));
        CHECK(p && p->bold == 0 && x && x->bold == 0);                                  /* only a label wholly inside the tags */
        ex_diagram_free(g);
    }

    test_syntax();
    test_styles();
    test_titles_curves_links();
    test_clusters();
    test_new_kinds();
    test_git_xy();
    test_req_sankey_packet_kanban();
    test_block_radar();
    test_c4_architecture();
    test_treemap();
    test_gantt_dates();
    test_golden("class1"); test_golden("state1"); test_golden("er1"); test_golden("pie1"); test_golden("gantt1");
    test_class();
    test_state();
    test_er();
    test_pie();
    test_gantt();
}

static int write_dump(const char *file) {
    size_t len = 0;
    char *src = ex_platform_read_file(file, &len), *buf = malloc(1 << 20);
    ExDiagram *d;
    if (!src || !buf) return 1;
    d = ex_diagram_parse(g_font, src, len);
    ex_diagram_dump(d, buf, 1 << 20);
    fputs(buf, stdout);
    ex_diagram_free(d); free(buf); free(src);
    return 0;
}

static int write_ppm(const char *file, const char *out) {
    size_t len = 0;
    char *src = ex_platform_read_file(file, &len);
    ExDiagram *d;
    ExRenderer *r;
    ExTheme theme;
    int w, h;
    uint8_t *rgb;
    FILE *f;
    float size = 16.0f;
    if (!src) return 1;
    d = ex_diagram_parse(g_font, src, len);
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    SDL_SetHint(SDL_HINT_RENDER_DRIVER, "software");
    r = ex_renderer_create("m", (int)(ex_diagram_width(d) * size) + 4, (int)(ex_diagram_height(d) * size) + 4);
    if (!r) return 1;
    ex_theme_init_builtin(&theme, EX_THEME_DARK);
    ex_renderer_clear(r, ex_theme_color(&theme, EX_COLOR_BACKGROUND));
    if (ex_diagram_error(d)) fprintf(stderr, "error: %s\n", ex_diagram_error(d));
    ex_diagram_draw(r, &theme, d, size, 2, 2);
    rgb = ex_renderer_read_rgb(r, &w, &h);
    f = fopen(out, "wb");
    if (!rgb || !f) return 1;
    fprintf(f, "P6\n%d %d\n255\n", w, h);
    fwrite(rgb, 3, (size_t)w * (size_t)h, f);
    fclose(f);
    free(rgb); ex_renderer_destroy(r); ex_diagram_free(d); free(src);
    return 0;
}

int main(int argc, char **argv) {
    ExFontLib *lib = ex_fontlib_create();
    CHECK(lib != NULL);
    g_font = ex_font_builtin(lib, EX_FONT_UI_REGULAR);
    CHECK(g_font != NULL);
    if (!g_font) return 1;
    if (argc > 2 && !strcmp(argv[1], "--dump")) return write_dump(argv[2]);
    if (argc > 3 && !strcmp(argv[1], "--ppm")) return write_ppm(argv[2], argv[3]);
    if (argc > 1) g_dir = argv[1];
    {
        int a, more = 0;
        for (a = 2; a < argc; a++) { if (!strcmp(argv[a], "--update")) update_goldens = 1; else if (!strcmp(argv[a], "--more")) more = 1; }
        if (more) test_more();
        else {
            test_golden("flow1"); test_golden("flow2"); test_golden("flow3"); test_golden("flow4"); test_golden("seq1"); test_golden("seq2");
            test_flowcharts();
            test_sequences();
            test_errors();
            test_cache();
            test_random();
            test_reading();
        }
    }
    ex_fontlib_destroy(lib);
    if (failures) fprintf(stderr, "%d check(s) failed\n", failures);
    return failures ? 1 : 0;
}
