/* Mermaid mind maps (2026-12-07): `mindmap`, then one node a line, its depth given by its indentation. A node is `text`, `id[text]` (square),
 * `id(text)` (rounded), `id((text))` (circle), `id))text((` (bang), `id)text(` (cloud), `id{{text}}` (hexagon); `::icon(...)` and `:::class` lines
 * and suffixes are read and ignored. The root is in the middle; its branches go to the right and the left (whichever side is shorter so far), each
 * branch in a color of its own, children stacked beside their parent and joined by curves. */
#include <stdlib.h>
#include <string.h>

#include "diagram_internal.h"

typedef struct MNode { char *text; int shape, parent, depth, side, color; float w, h, sub, x, y; } MNode;   /* sub: the height of the subtree */

enum { MM_MAX = 1500 };

static int shape_of(const char *s, size_t n, size_t *t0, size_t *t1) {   /* the shape and the text's span inside the brackets */
    size_t i = 0;
    static const struct { const char *open, *close; int shape; } br[] = {
        {"((", "))", EXD_ELLIPSE}, {"))", "((", EXD_HEXAGON}, {"{{", "}}", EXD_HEXAGON}, {"[", "]", EXD_RECT}, {"(", ")", EXD_ROUND}, {")", "(", EXD_ROUND},
    };
    size_t k;
    while (i < n && s[i] != '[' && s[i] != '(' && s[i] != ')' && s[i] != '{') i++;
    if (i == n) { *t0 = 0; *t1 = n; return -1; }
    for (k = 0; k < sizeof br / sizeof br[0]; k++) {
        size_t lo = strlen(br[k].open), lc = strlen(br[k].close);
        if (n - i >= lo + lc && !strncmp(s + i, br[k].open, lo) && !strncmp(s + n - lc, br[k].close, lc)) { *t0 = i + lo; *t1 = n - lc; return br[k].shape; }
    }
    *t0 = 0; *t1 = n;
    return -1;
}

/* the height of a subtree and where its nodes go: x grows away from the root on `dir` (+1 right, -1 left) */
static float measure(MNode *m, int nm, int v) {
    int i;
    float sum = 0;
    int kids = 0;
    for (i = v + 1; i < nm; i++) if (m[i].parent == v) { sum += measure(m, nm, i); kids++; }
    if (kids) sum += 0.6f * (float)(kids - 1);
    m[v].sub = sum > m[v].h ? sum : m[v].h;
    return m[v].sub;
}
static void place(MNode *m, int nm, int v, float x, float top, int dir) {
    int i;
    float kids_h = 0, y;
    int kids = 0;
    m[v].x = x; m[v].y = top + m[v].sub / 2.0f;
    for (i = v + 1; i < nm; i++) if (m[i].parent == v) { kids_h += m[i].sub; kids++; }
    if (kids) kids_h += 0.6f * (float)(kids - 1);
    y = m[v].y - kids_h / 2.0f;
    for (i = v + 1; i < nm; i++) if (m[i].parent == v) {
        place(m, nm, i, x + (float)dir * (m[v].w / 2.0f + 2.4f + m[i].w / 2.0f), y, dir);
        y += m[i].sub + 0.6f;
    }
}

int dg_mindmap(ExDiagram *d, DgLines *L) {
    MNode *m = NULL;
    int nm = 0, cap = 0, i, stack_n = 0;
    int stack_node[64], stack_ind[64];
    const char *line;
    size_t ln;
    while (!d->has_err && dg_next_line(L, &line, &ln)) {
        int ind = dg_indent(L, line), shape, parent = -1;
        size_t t0, t1, e = ln, idl;
        {   /* a quoted label may go on over several lines */
            int tries = 0;
            size_t k, q = 0;
            for (k = 0; k < ln; k++) if (line[k] == '"') q++;
            while ((q & 1) && tries++ < 60) {
                const char *l2;
                size_t n2;
                DgLines save = *L;
                if (!dg_next_line(L, &l2, &n2)) { *L = save; break; }
                for (k = 0; k < n2; k++) if (l2[k] == '"') q++;
                ln = (size_t)(l2 + n2 - line);
            }
        }
        if (ln >= 2 && line[0] == ':' && line[1] == ':') continue;                /* ::icon(...) */
        if (ln >= 3 && !strncmp(line, ":::", 3)) continue;
        if (ln > 8 && (!strncmp(line, "accTitle", 8) || !strncmp(line, "accDescr", 8))) continue;
        {   /* a :::class after the node */
            size_t k;
            for (k = 0; k + 2 < ln; k++) if (line[k] == ':' && line[k + 1] == ':' && line[k + 2] == ':') { e = k; break; }
            while (e > 0 && line[e - 1] == ' ') e--;
        }
        if (e == 0) continue;
        shape = shape_of(line, e, &t0, &t1);
        if (shape < 0) { t0 = 0; t1 = e; }
        idl = t0; (void)idl;
        while (stack_n > 0 && stack_ind[stack_n - 1] >= ind) stack_n--;
        if (stack_n > 0) parent = stack_node[stack_n - 1];
        else if (nm > 0) { dg_fail(d, "a mind map has one root: %.*s", (int)(e > 30 ? 30 : e), line); break; }
        if (nm >= MM_MAX) { dg_fail(d, "more than %d nodes", MM_MAX); break; }
        if (nm == cap) { int nc = cap ? cap * 2 : 32; MNode *t = realloc(m, (size_t)nc * sizeof *t); if (!t) { dg_fail(d, "out of memory"); break; } m = t; cap = nc; }
        memset(&m[nm], 0, sizeof m[nm]);
        m[nm].text = dg_clean_label(line + t0, t1 - t0);
        m[nm].shape = shape;
        m[nm].parent = parent;
        m[nm].depth = parent >= 0 ? m[parent].depth + 1 : 0;
        if (!m[nm].text) { dg_fail(d, "out of memory"); break; }
        if (stack_n < 64) { stack_node[stack_n] = nm; stack_ind[stack_n] = ind; stack_n++; }
        nm++;
    }
    if (!d->has_err && nm == 0) dg_fail(d, "the mind map is empty");
    if (d->has_err) goto done;
    {
        float right = 0, left = 0, rtop, ltop;
        int nb = 0;
        for (i = 0; i < nm; i++) {
            float tw, th, size = i == 0 ? 1.15f : m[i].depth == 1 ? 1.0f : 0.92f;
            dg_text_size(d, m[i].text, strlen(m[i].text), size, &tw, &th);
            m[i].w = tw + (m[i].shape == EXD_ELLIPSE ? 2.6f : m[i].shape == EXD_HEXAGON ? 2.4f : 1.4f);
            m[i].h = th + (m[i].shape == EXD_ELLIPSE ? 1.6f : 0.8f);
            if (m[i].shape == EXD_ELLIPSE && m[i].h < m[i].w * 0.55f) m[i].h = m[i].w * 0.55f;
            if (i > 0) m[i].color = m[i].depth == 1 ? EXD_C_CAT + (nb++ % 13) : m[m[i].parent].color;
        }
        measure(m, nm, 0);
        for (i = 1; i < nm; i++) if (m[i].parent == 0) {   /* each branch to the shorter side; the right first */
            if (right <= left) { m[i].side = 1; right += m[i].sub + 0.8f; } else { m[i].side = -1; left += m[i].sub + 0.8f; }
        }
        m[0].x = 0; m[0].y = 0;
        rtop = -right / 2.0f; ltop = -left / 2.0f;
        for (i = 1; i < nm; i++) if (m[i].parent == 0) {
            float *top = m[i].side > 0 ? &rtop : &ltop;
            place(m, nm, i, (float)m[i].side * (m[0].w / 2.0f + 3.0f + m[i].w / 2.0f), *top, m[i].side);
            *top += m[i].sub + 0.8f;
        }
        for (i = 1; i < nm; i++) {   /* the links first, from the side of the parent to the side of the child */
            const MNode *p = &m[m[i].parent];
            float dir = m[i].x > p->x ? 1.0f : -1.0f, q[8];
            q[0] = p->x + dir * p->w / 2.0f; q[1] = p->y;
            q[6] = m[i].x - dir * m[i].w / 2.0f; q[7] = m[i].y;
            q[2] = (q[0] + q[6]) / 2.0f; q[3] = q[1]; q[4] = q[2]; q[5] = q[7];
            if (m[i].parent == 0) { q[0] = p->x; q[1] = p->y; q[2] = (p->x + q[6]) / 2.0f; }
            {
                int nc = 0;
                float *cv = dg_basis(q, 4, &nc);
                ExDItem *it = cv ? dg_line(d, cv, (size_t)nc, m[i].color, 0, 0, 0) : dg_line(d, q, 4, m[i].color, 0, 0, 0);
                if (it) it->width = m[i].depth == 1 ? 0.22f : 0.12f;
                free(cv);
            }
        }
        for (i = 0; i < nm; i++) {
            const MNode *v = &m[i];
            float size = i == 0 ? 1.15f : v->depth == 1 ? 1.0f : 0.92f;
            int shape = v->shape >= 0 ? v->shape : (i == 0 ? EXD_ELLIPSE : EXD_ROUND);
            size_t bi = d->n, ti;
            if (i == 0) dg_box(d, shape, v->x - v->w / 2.0f, v->y - v->h / 2.0f, v->w, v->h, EXD_C_ACCENT, EXD_C_ACCENT);
            else dg_box(d, shape, v->x - v->w / 2.0f, v->y - v->h / 2.0f, v->w, v->h, v->shape >= 0 || v->depth == 1 ? v->color : EXD_C_NODE_FILL, v->color);
            ti = d->n;
            {
                int lines = 1;
                const char *c;
                for (c = v->text; *c; c++) if (*c == '\n') lines++;
                dg_label(d, v->x, v->y - (float)(lines - 1) * dg_line_height() * size / 2.0f, v->text, strlen(v->text), 0, size, EXD_C_TEXT, i == 0);
            }
            if (ti < d->n && bi < d->n && d->items[bi].fill != EXD_C_NODE_FILL) { d->items[ti].stroke = EXD_C_BEST; d->items[ti].fill = d->items[bi].fill; }
        }
    }
    dg_finalize(d, 0.8f);
done:
    for (i = 0; i < nm; i++) free(m[i].text);
    free(m);
    return d->has_err ? -1 : 0;
}
