#include <stdlib.h>
#include <string.h>

#include "exhaust_ui.h"
#include "exhaust_canvasview.h"
#include "exhaust_graphview.h"
#include "reading_view.h"

/* The ids of the rows of a list or of the file tree (they are nodes with no widget of their own): a marker bit, whether it is a list's row, the widget's id and the row.
 * (They used to be 0x100000000 + widget * 65536 + row, which ran into the list rows' range once a widget's id passed 65535: a long session.) */
#define ROW_BIT (1ull << 62)
#define LIST_BIT (1ull << 61)
static uint64_t row_id(const ExWidget *w, int list, size_t row) { return ROW_BIT | (list ? LIST_BIT : 0) | ((uint64_t)w->id << 16) | (uint64_t)(row & 0xffff); }
static int is_row_id(uint64_t id) { return (id & ROW_BIT) != 0; }

static ExA11yRole role_of(const ExWidget *w) {
    switch (w->role) {
    case EX_ROLE_WINDOW: return EX_A11Y_WINDOW;
    case EX_ROLE_LABEL: return EX_A11Y_LABEL;
    case EX_ROLE_BUTTON: return EX_A11Y_BUTTON;
    case EX_ROLE_TEXT_INPUT: return EX_A11Y_TEXT_INPUT;
    case EX_ROLE_TREE: return EX_A11Y_TREE;
    case EX_ROLE_LIST: return EX_A11Y_LIST;
    default: return EX_A11Y_GROUP;
    }
}

/* A box with no name, no text and nothing to do is layout (a row that holds a label, a drawn line, a spacer): a screen reader has nothing to say about it, so it
 * has no node and its children hang from its parent's (ISSUES 147: the settings pages read as groups with no name). */
static int transparent(const ExWidget *w) {
    return w->parent && w->type == EX_WIDGET_BOX && !w->focusable && !w->on_click && !w->scrollable && (!w->name || !w->name[0]) && (!w->text || !w->text[0]);
}

static int sync_widget(const ExUi *ui, const ExWidget *w, uint64_t parent, ExA11yTree *t) {
    const ExWidget *c;
    unsigned actions = 0;
    if (w->hidden) return 0;                 /* hidden widgets are not in the accessibility tree (their old node is removed) */
    if (transparent(w)) {
        for (c = w->first_child; c; c = c->next) if (sync_widget(ui, c, parent, t)) return -1;
        return 0;
    }
    const char *name = w->name ? w->name : (w->text ? w->text : "");
    float bx = w->x, by = w->y, bw = w->w, bh = w->h;
    if (ex_a11y_set_node(t, w->id, parent, role_of(w), name)) return -1;
    if (w->type == EX_WIDGET_BUTTON && w->on_click) actions |= EX_A11Y_ACTION_CLICK;
    if (w->focusable) actions |= EX_A11Y_ACTION_FOCUS;
    ex_a11y_set_actions(t, w->id, actions);
    if (w->parent && (w->parent->type == EX_WIDGET_EDITOR || w->parent->type == EX_WIDGET_READING)) {    /* the inline title scrolls with its note: report only the part inside it (ISSUES 147) */
        const ExWidget *p = w->parent;
        float x0 = bx > p->x ? bx : p->x, y0 = by > p->y ? by : p->y;
        float x1 = bx + bw < p->x + p->w ? bx + bw : p->x + p->w, y1 = by + bh < p->y + p->h ? by + bh : p->y + p->h;
        if (x1 <= x0 || y1 <= y0) { bx = by = bw = bh = 0; } else { bx = x0; by = y0; bw = x1 - x0; bh = y1 - y0; }
    }
    ex_a11y_set_bounds(t, w->id, bx, by, bw, bh);
    if (w->type == EX_WIDGET_EDITOR && w->editor) {
        char *text = ex_buffer_text(ex_doc_buffer(ex_editor_doc(w->editor)), NULL);
        ex_a11y_set_value(t, w->id, text ? text : "");
        free(text);
    } else if (w->type == EX_WIDGET_READING && w->reading) {
        char *text = ex_readingview_plain_text(w->reading);         /* a screen reader reads the note as plain text */
        ex_a11y_set_value(t, w->id, text ? text : "");
        free(text);
    } else if (w->type == EX_WIDGET_GRAPH) {
        char *text = ex_graphview_summary(w);                      /* counts, and the selected node */
        ex_a11y_set_value(t, w->id, text ? text : "");
        free(text);
    } else if (w->type == EX_WIDGET_CANVAS) {
        char *text = ex_canvasview_summary(w);                     /* counts, and what is selected */
        ex_a11y_set_value(t, w->id, text ? text : "");
        free(text);
    } else if (w->type == EX_WIDGET_LABEL && w->name && w->text && strcmp(w->name, w->text) != 0) {
        ex_a11y_set_value(t, w->id, w->text);                     /* a widget named for what it is ("Save state") reads what it shows ("Saved") */
    } else {
        ex_a11y_set_value(t, w->id, "");
    }
    if (w->type == EX_WIDGET_TREE && w->vault) { /* the visible rows are tree items below the tree */
        size_t i, rows = ex_vault_row_count(w->vault);
        float trh = ex_tree_row_height((ExUi *)ui, w);
        for (i = 0; i < rows && i < 2000; i++) {                  /* the first 2000 rows: the tree is built only while a screen reader is attached, a few times a second */
            const ExNode *n = ex_vault_row(w->vault, i, NULL);
            uint64_t id = row_id(w, 0, i);
            if (n && ex_a11y_set_node(t, id, w->id, EX_A11Y_TREE_ITEM, n->name) == 0) {
                float y = w->y - w->tree_scroll + (float)i * trh;          /* a row inside the view has its box: a reader can show it, and a script can click it */
                ex_a11y_set_actions(t, id, EX_A11Y_ACTION_CLICK);
                if (y >= w->y && y + trh <= w->y + w->h + 0.5f) ex_a11y_set_bounds(t, id, w->x, y, w->w, trh);
                else ex_a11y_set_bounds(t, id, 0, 0, 0, 0);
            }
        }
    }
    if (w->type == EX_WIDGET_LIST) {            /* the rows are list items below the list */
        size_t i, rows = ex_list_count(w);
        float lrh = ex_list_row_height(w);
        for (i = 0; i < rows && i < 2000; i++) {
            const ExListRow *row = ex_list_row(w, i);
            uint64_t id = row_id(w, 1, i);
            if (row && ex_a11y_set_node(t, id, w->id, EX_A11Y_LIST_ITEM, row->text ? row->text : "") == 0) {
                float y = w->y - ex_list_scroll_y(w) + (float)i * lrh;
                ex_a11y_set_actions(t, id, EX_A11Y_ACTION_CLICK);
                if (y >= w->y && y + lrh <= w->y + w->h + 0.5f) ex_a11y_set_bounds(t, id, w->x, y, w->w, lrh);
                else ex_a11y_set_bounds(t, id, 0, 0, 0, 0);
            }
        }
    }
    (void)ui;
    for (c = w->first_child; c; c = c->next) if (sync_widget(ui, c, w->id, t)) return -1;
    return 0;
}

/* Collects the ids of the widgets that exist, to remove the nodes that do not. */
static size_t collect(const ExWidget *w, uint64_t *ids, size_t n, size_t cap) {
    for (; w; w = w->next) {
        if (w->hidden) continue;
        if (!transparent(w)) { if (n < cap) ids[n] = w->id; n++; }
        n = collect(w->first_child, ids, n, cap);
    }
    return n;
}

static int cmp_id(const void *a, const void *b) { uint64_t x = *(const uint64_t *)a, y = *(const uint64_t *)b; return x < y ? -1 : x > y; }

/* ids must be sorted (the search was a walk over all of them for each node of the tree: quadratic in the number of widgets, R2). */
static int exists(const uint64_t *ids, size_t n, uint64_t id) {
    size_t lo = 0, hi = n;
    while (lo < hi) { size_t mid = (lo + hi) / 2; if (ids[mid] < id) lo = mid + 1; else hi = mid; }
    return lo < n && ids[lo] == id;
}

int ex_ui_a11y_sync(ExUi *ui, ExWidget *root, ExA11yTree *t) { return ex_ui_a11y_sync_with(ui, root, NULL, t); }

/* overlay: the window's dialog or popup layer (ex_panels_overlay), drawn over root from a tree of its own; it is the root's last child here, so a screen reader
 * reads the quick switcher, the command palette and every dialog (it read none of them before: found by the QA scenarios). */
int ex_ui_a11y_sync_with(ExUi *ui, ExWidget *root, ExWidget *overlay, ExA11yTree *t) {
    size_t n = ex_widget_count(root) + (overlay ? ex_widget_count(overlay) : 0), have = ex_a11y_count(t), i, got;
    uint64_t *ids = malloc((n ? n : 1) * sizeof *ids), *stale;
    ExA11yInfo info;
    if (!ids) return -1;
    got = collect(root, ids, 0, n);   /* hidden widgets are not collected, so got can be less than n */
    if (overlay && !overlay->hidden) got = collect(overlay, ids, got, n);
    if (got > 1) qsort(ids, got, sizeof *ids, cmp_id);
    /* remove nodes whose widgets are gone: walk the tree from the root and collect the stale ids first */
    stale = malloc((have ? have : 1) * sizeof *stale);
    if (stale) {
        size_t ns = 0, head = 0, queue_cap = have ? have : 1;
        uint64_t *queue = malloc(queue_cap * sizeof *queue);
        if (queue && ex_a11y_root(t)) {
            size_t qn = 0;
            queue[qn++] = ex_a11y_root(t);
            while (head < qn) {
                uint64_t id = queue[head++];
                size_t c;
                if (!is_row_id(id) && !exists(ids, got, id)) { stale[ns++] = id; continue; } /* its subtree goes with it */
                if (is_row_id(id)) { stale[ns++] = id; continue; }                              /* the rows are rebuilt below */
                if (ex_a11y_get(t, id, &info) == 0)
                    for (c = 0; c < info.child_count && qn < queue_cap; c++) queue[qn++] = ex_a11y_child(t, id, c);
            }
        }
        free(queue);
        for (i = 0; i < ns; i++) ex_a11y_remove(t, stale[i]);
        free(stale);
    }
    /* a root that changed identity replaces the old tree */
    if (ex_a11y_root(t) && ex_a11y_root(t) != root->id) ex_a11y_remove(t, ex_a11y_root(t));
    free(ids);
    if (sync_widget(ui, root, 0, t)) return -1;
    if (overlay && sync_widget(ui, overlay, root->id, t)) return -1;
    ex_a11y_set_focus(t, ex_ui_focus(ui) ? ex_ui_focus(ui)->id : 0);
    return 0;
}

/* The widget with an id, in the tree under root. */
static ExWidget *widget_by_id(ExWidget *w, uint64_t id) {
    ExWidget *c;
    for (; w; w = w->next) {
        if (w->id == id) return w;
        if ((c = widget_by_id(w->first_child, id)) != NULL) return c;
    }
    return NULL;
}

/* An action the screen reader asked for (the adapter's queue, on the interface thread): press a button, press a row of a list or of the file tree (as Enter on it
 * does), or move the focus. 0 when it was done, -1 when the node is gone, hidden or cannot do that. */
int ex_ui_a11y_action(ExUi *ui, ExWidget *root, uint64_t id, unsigned action) { return ex_ui_a11y_action_with(ui, root, NULL, id, action); }

int ex_ui_a11y_action_with(ExUi *ui, ExWidget *root, ExWidget *overlay, uint64_t id, unsigned action) {
    ExWidget *w;
    if (is_row_id(id)) {
        size_t row = (size_t)(id & 0xffff);
        w = widget_by_id(root, (id >> 16) & 0xffffffffffull);
        if (!w && overlay) w = widget_by_id(overlay, (id >> 16) & 0xffffffffffull);
        if (action != EX_A11Y_ACTION_CLICK || !w || w->hidden || w->disabled) return -1;
        if ((id & LIST_BIT) && w->type == EX_WIDGET_LIST && row < ex_list_count(w)) { ex_list_press_row(ui, w, row); return 0; }
        if (!(id & LIST_BIT) && w->type == EX_WIDGET_TREE && w->vault && row < ex_vault_row_count(w->vault)) { ex_tree_press_row(w, row); return 0; }
        return -1;
    }
    w = widget_by_id(root, id);
    if (!w && overlay) w = widget_by_id(overlay, id);
    if (!w || w->hidden || w->disabled) return -1;
    if (action == EX_A11Y_ACTION_CLICK && w->type == EX_WIDGET_BUTTON && w->on_click) { w->on_click(w, w->on_click_user); return 0; }
    if (action == EX_A11Y_ACTION_FOCUS && w->focusable) { ex_ui_set_focus(ui, w); return 0; }
    return -1;
}
