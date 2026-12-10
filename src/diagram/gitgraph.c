/* Mermaid git graphs (2026-12-07): `gitGraph` (optionally `LR:`, `TB:` or `BT:`), then `commit` (with `id: "x"`, `msg: "x"`, `tag: "x"`,
 * `type: NORMAL | REVERSE | HIGHLIGHT`), `branch name` (with `order: n`), `checkout name` and `switch name`, `merge name` (with `id`, `tag`, `type`),
 * `cherry-pick id: "x"` (with `parent: "x"`). Every commit has a column of its own; every branch a lane in its color (main first, then by `order:`
 * or creation), drawn from where it starts; a branch's first commit is joined to the commit it started from, a merge to the branch's last commit.
 * Commit ids are shown only when given (Mermaid makes random ones); messages and tags are shown. Errors as in Mermaid: an unknown branch, a branch
 * that exists, merging a branch into itself or a branch with no commits. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "diagram_internal.h"

typedef struct GCommit { char *id, *label, *tag; int branch, type, p1, p2, auto_id; } GCommit;   /* type: 0 normal, 1 reverse, 2 highlight, 3 merge, 4 cherry-pick */
typedef struct GBranch { char *name; int order, last, lane, first_parent, start_seq; } GBranch;

enum { GG_MAX_COMMITS = 2000, GG_MAX_BRANCHES = 64 };

/* the value of `key: "value"` or `key: value` in s (NULL if absent; malloc'ed) */
static char *attr(const char *s, size_t n, const char *key) {
    size_t kl = strlen(key), i;
    for (i = 0; i + kl < n; i++) {
        size_t p, e;
        if (strncmp(s + i, key, kl) || (i > 0 && s[i - 1] != ' ')) continue;
        p = i + kl;
        while (p < n && s[p] == ' ') p++;
        if (p >= n || s[p] != ':') continue;
        p++;
        while (p < n && s[p] == ' ') p++;
        if (p < n && s[p] == '"') { e = p + 1; while (e < n && s[e] != '"') e++; return dg_strndup(s + p + 1, e - p - 1); }
        e = p;
        while (e < n && s[e] != ' ') e++;
        return dg_strndup(s + p, e - p);
    }
    return NULL;
}
static int word(const char *s, size_t n, const char *w) { size_t l = strlen(w); return n >= l && !strncmp(s, w, l) && (n == l || s[l] == ' ' || s[l] == ':'); }
static char *name_after(const char *s, size_t n, size_t kl) {   /* `branch name order: 2` -> name (quotes allowed) */
    size_t p = kl, e;
    while (p < n && s[p] == ' ') p++;
    if (p < n && s[p] == '"') { e = p + 1; while (e < n && s[e] != '"') e++; return dg_strndup(s + p + 1, e - p - 1); }
    e = p;
    while (e < n && s[e] != ' ') e++;
    return e > p ? dg_strndup(s + p, e - p) : NULL;
}

int dg_gitgraph(ExDiagram *d, DgLines *L, const char *first, size_t flen) {
    GCommit *c = NULL;
    GBranch b[GG_MAX_BRANCHES];
    int nc = 0, capc = 0, nb = 1, cur = 0, i, k, dir = 0;
    const char *line;
    size_t ln;
    memset(b, 0, sizeof b);
    b[0].name = dg_config(d, "mainBranchName");
    if (!b[0].name || !*b[0].name) { free(b[0].name); b[0].name = dg_strndup("main", 4); } b[0].last = -1; b[0].order = 0; b[0].first_parent = -1;
    if (flen > 8) { const char *o = first + 8; while (*o == ' ' && o < first + flen) o++; if (!strncmp(o, "TB", 2)) dir = 1; else if (!strncmp(o, "BT", 2)) dir = 2; }
    while (!d->has_err && dg_next_line(L, &line, &ln)) {
        if (ln >= 8 && (!strncmp(line, "accTitle", 8) || !strncmp(line, "accDescr", 8))) continue;
        if (word(line, ln, "commit") || word(line, ln, "merge") || word(line, ln, "cherry-pick")) {
            int is_merge = word(line, ln, "merge"), is_cp = word(line, ln, "cherry-pick"), other = -1, src = -1;
            char *id, *tag, *msg, *type, *cp_parent = NULL;
            if (is_merge) {
                char *nm = name_after(line, ln, 5);
                for (k = 0; k < nb && nm; k++) if (!strcmp(b[k].name, nm)) other = k;
                if (other < 0) dg_fail(d, "merge: no branch named %s", nm ? nm : "");
                else if (other == cur) dg_fail(d, "a branch cannot be merged into itself: %s", nm);
                else if (b[other].last < 0) dg_fail(d, "merge: the branch %s has no commits", nm);
                else if (b[other].last == b[cur].last) dg_fail(d, "merge: %s has nothing new", nm);
                free(nm);
                if (d->has_err) break;
            }
            id = attr(line, ln, "id"); tag = attr(line, ln, "tag"); msg = attr(line, ln, "msg"); type = attr(line, ln, "type");
            if (is_cp) {
                for (k = 0; k < nc && id; k++) if (c[k].id && !c[k].auto_id && !strcmp(c[k].id, id)) src = k;
                if (src < 0) { dg_fail(d, "cherry-pick: no commit with the id %s", id ? id : ""); free(id); free(tag); free(msg); free(type); break; }
                if (c[src].branch == cur) { dg_fail(d, "cherry-pick: the commit is on this branch already"); free(id); free(tag); free(msg); free(type); break; }
                {   /* a merge commit is picked from one of its parents, named by `parent:` (as Mermaid asks); the label says which (ISSUES 140) */
                    char *par = attr(line, ln, "parent");
                    if (c[src].type == 3 || par) {
                        int ok = 0, pp[2] = { c[src].p1, c[src].p2 }, q;
                        if (!par) dg_fail(d, "cherry-pick: %s is a merge commit, so it needs parent: and the id of one of its parents", id);
                        else for (q = 0; q < 2; q++) if (pp[q] >= 0 && c[pp[q]].id && !strcmp(c[pp[q]].id, par)) ok = 1;
                        if (par && !ok) dg_fail(d, "cherry-pick: %s is not a parent of %s", par, id);
                        if (d->has_err) { free(par); free(id); free(tag); free(msg); free(type); break; }
                        cp_parent = par;
                    }
                }
            }
            if (nc >= GG_MAX_COMMITS) { dg_fail(d, "more than %d commits", GG_MAX_COMMITS); free(id); free(tag); free(msg); free(type); free(cp_parent); break; }
            if (nc == capc) { int n2 = capc ? capc * 2 : 32; GCommit *t = realloc(c, (size_t)n2 * sizeof *t); if (!t) { dg_fail(d, "out of memory"); free(id); free(tag); free(msg); free(type); free(cp_parent); break; } c = t; capc = n2; }
            memset(&c[nc], 0, sizeof c[nc]);
            c[nc].auto_id = !id || is_cp;
            if (is_cp) { char lab[240]; if (cp_parent) snprintf(lab, sizeof lab, "cherry-pick: %s | parent: %s", id, cp_parent); else snprintf(lab, sizeof lab, "cherry-pick: %s", id); c[nc].label = dg_strndup(lab, strlen(lab)); free(id); id = NULL; free(msg); free(cp_parent); cp_parent = NULL; }
            else if (msg) c[nc].label = msg;
            else if (id) c[nc].label = dg_strndup(id, strlen(id));
            c[nc].id = id;
            c[nc].tag = tag;
            c[nc].branch = cur;
            c[nc].type = is_merge ? 3 : is_cp ? 4 : 0;
            if (type) { if (!strcmp(type, "REVERSE")) c[nc].type = 1; else if (!strcmp(type, "HIGHLIGHT")) c[nc].type = 2; free(type); }
            c[nc].p1 = b[cur].last >= 0 ? b[cur].last : b[cur].first_parent;
            c[nc].p2 = is_merge ? b[other].last : -1;
            b[cur].last = nc;
            nc++;
            continue;
        }
        if (word(line, ln, "branch")) {
            char *nm = name_after(line, ln, 6), *ord = attr(line, ln, "order");
            if (!nm) { dg_fail(d, "a branch needs a name"); free(ord); break; }
            for (k = 0; k < nb; k++) if (!strcmp(b[k].name, nm)) { dg_fail(d, "the branch %s exists already", nm); break; }
            if (d->has_err || nb >= GG_MAX_BRANCHES) { if (!d->has_err) dg_fail(d, "more than %d branches", GG_MAX_BRANCHES); free(nm); free(ord); break; }
            b[nb].name = nm; b[nb].order = ord ? atoi(ord) : 1000 + nb; b[nb].last = -1; b[nb].first_parent = b[cur].last; b[nb].start_seq = nc;
            free(ord);
            cur = nb++;
            continue;
        }
        if (word(line, ln, "checkout") || word(line, ln, "switch")) {
            char *nm = name_after(line, ln, word(line, ln, "switch") ? 6 : 8);
            int f = -1;
            for (k = 0; k < nb && nm; k++) if (!strcmp(b[k].name, nm)) f = k;
            if (f < 0) { dg_fail(d, "checkout: no branch named %s", nm ? nm : ""); free(nm); break; }
            free(nm);
            cur = f;
            continue;
        }
        dg_fail(d, "unknown line: %.*s", (int)(ln > 30 ? 30 : ln), line);
    }
    if (d->has_err) goto done;
    {
        int order[GG_MAX_BRANCHES], used = 0;
        const float col = 3.2f, r = 0.6f;
        float lane = 3.4f;
        float left = 0, label_w = 0, x0, last_x, *cxs = malloc((size_t)(nc ? nc : 1) * sizeof(float)), *lw = calloc((size_t)(nc ? nc : 1), sizeof(float));
        if (!cxs || !lw) { free(cxs); free(lw); dg_fail(d, "out of memory"); goto done; }
        for (i = 0; i < nb; i++) order[i] = i;
        for (i = 1; i < nb; i++) { int v = order[i], j = i - 1; while (j >= 0 && b[order[j]].order > b[v].order) { order[j + 1] = order[j]; j--; } order[j + 1] = v; }
        for (i = 0; i < nb; i++) b[order[i]].lane = used++;
        for (i = 0; i < nb; i++) { float tw, th; dg_text_size(d, b[i].name, strlen(b[i].name), 0.9f, &tw, &th); if (tw + 1.2f > label_w) label_w = tw + 1.2f; }
        if (dir && label_w + 0.8f > lane) lane = label_w + 0.8f;   /* side by side at the top */
        x0 = left + label_w + 1.6f;
        for (i = 0; i < nc; i++) if (c[i].label) { float tw, th; dg_text_size(d, c[i].label, strlen(c[i].label), 0.72f, &tw, &th); lw[i] = tw; }
        char *sb = dg_config(d, "showBranches"), *sl = dg_config(d, "showCommitLabel");
        int show_branches = !(sb && !strcmp(sb, "false")), show_labels = !(sl && !strcmp(sl, "false"));
        free(sb); free(sl);
        if (!show_branches) { label_w = 0; x0 = left + 1.0f; }
        for (i = 0; i < nc; i++) {   /* a column for every commit, wide enough for its label and its neighbour's */
            float need = show_labels && i > 0 ? (lw[i - 1] + lw[i]) / 2.0f + 0.6f : 0.0f;
            cxs[i] = i == 0 ? x0 : cxs[i - 1] + (need > col ? need : col);
        }
        last_x = nc ? cxs[nc - 1] : x0;
        for (i = 0; i < nb; i++) {   /* lanes and the branch names */
            float y = (float)b[i].lane * lane, q[4];
            int color = EXD_C_CAT + i % 13;
            size_t ti;
            q[0] = x0 - 0.8f; q[1] = y; q[2] = last_x + 1.0f; q[3] = y;
            dg_line(d, q, 2, color, 1, 0, 0);
            if (!show_branches) continue;
            dg_box(d, EXD_ROUND, left, y - 0.8f, label_w, 1.6f, color, color);
            ti = d->n;
            dg_label(d, left + label_w / 2.0f, y, b[i].name, strlen(b[i].name), 0, 0.9f, EXD_C_BEST, 1);
            if (ti < d->n) d->items[ti].fill = (uint8_t)color;
        }
        for (i = 0; i < nc; i++) {   /* the links: a branch's first commit from where it started, a merge from the other branch's commit */
            float cx = cxs[i], cy = (float)b[c[i].branch].lane * lane;
            int pk;
            for (pk = 0; pk < 2; pk++) {
                int p = pk ? c[i].p2 : c[i].p1;
                float px, py, q[6];
                ExDItem *it;
                if (p < 0) continue;
                px = cxs[p]; py = (float)b[c[p].branch].lane * lane;
                q[0] = px; q[1] = py; q[4] = cx; q[5] = cy;
                if (py == cy) { it = dg_line(d, (float[]){px, py, cx, cy}, 2, EXD_C_CAT + c[i].branch % 13, 0, 0, 0); }
                else {
                    int nc2 = 0;
                    float *cv;
                    if (pk == 0) { q[2] = px; q[3] = cy; } else { q[2] = cx; q[3] = py; }   /* a branch turns at its start; a merge turns at its end */
                    cv = dg_basis(q, 3, &nc2);
                    it = cv ? dg_line(d, cv, (size_t)nc2, EXD_C_CAT + (pk ? c[p].branch : c[i].branch) % 13, 0, 0, 0) : NULL;
                    free(cv);
                }
                if (it) it->width = 0.2f;
            }
        }
        for (i = 0; i < nc; i++) {   /* the commits, their labels and tags */
            float cx = cxs[i], cy = (float)b[c[i].branch].lane * lane;
            int color = EXD_C_CAT + c[i].branch % 13;
            if (c[i].type == 2) dg_box(d, EXD_RECT, cx - r, cy - r, 2 * r, 2 * r, color, EXD_C_NODE_STROKE);
            else if (c[i].type == 3) dg_box(d, EXD_ELLIPSE, cx - r, cy - r, 2 * r, 2 * r, EXD_C_PANEL, color);
            else dg_box(d, EXD_ELLIPSE, cx - r, cy - r, 2 * r, 2 * r, color, c[i].type == 4 ? EXD_C_NODE_STROKE : color);
            if (c[i].type == 1) {   /* reverse: a cross */
                float a[4], e[4];
                a[0] = cx - r * 0.6f; a[1] = cy - r * 0.6f; a[2] = cx + r * 0.6f; a[3] = cy + r * 0.6f;
                e[0] = cx - r * 0.6f; e[1] = cy + r * 0.6f; e[2] = cx + r * 0.6f; e[3] = cy - r * 0.6f;
                dg_line(d, a, 2, EXD_C_NODE_STROKE, 0, 0, 0); dg_line(d, e, 2, EXD_C_NODE_STROKE, 0, 0, 0);
            }
            if (c[i].label && show_labels) dg_label(d, cx, cy + r + 0.8f, c[i].label, strlen(c[i].label), 0, 0.72f, EXD_C_MUTED, 0);
            if (c[i].tag) {
                float tw, th;
                dg_text_size(d, c[i].tag, strlen(c[i].tag), 0.72f, &tw, &th);
                dg_box(d, EXD_ROUND, cx - tw / 2.0f - 0.3f, cy - r - 0.5f - th - 0.2f, tw + 0.6f, th + 0.2f, EXD_C_NOTE_FILL, EXD_C_NODE_STROKE);
                dg_label(d, cx, cy - r - 0.5f - th / 2.0f - 0.1f, c[i].tag, strlen(c[i].tag), 0, 0.72f, EXD_C_TEXT, 0);
            }
        }
        if (dir) {   /* top to bottom (or bottom to top): turned, with the branch names kept flat at the top */
            dg_transpose(d, 0, dir == 2);
            for (i = 0; i < (int)d->n; i++) {
                ExDItem *it = &d->items[i];
                if (it->kind == EXD_ROUND && it->h == label_w && it->w == 1.6f && i + 1 < (int)d->n && d->items[i + 1].kind == EXD_TEXT && d->items[i + 1].bold) {
                    float cx = it->x + it->w / 2.0f, cy = it->y + it->h / 2.0f;
                    it->w = label_w; it->h = 1.6f; it->x = cx - label_w / 2.0f; it->y = cy - 0.8f;
                }
            }
        }
        free(cxs); free(lw);
    }
    dg_finalize(d, 0.8f);
done:
    for (i = 0; i < nc; i++) { free(c[i].id); free(c[i].label); free(c[i].tag); }
    for (i = 0; i < nb; i++) free(b[i].name);
    free(c);
    return d->has_err ? -1 : 0;
}
