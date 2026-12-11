/* The workspace: what is open and where. Windows hold a tree of panes: a *group* is a strip
 * of tabs with one active tab, a *split* places groups (and further splits) side by side or
 * one above the other. There is one main window and any number of pop-out windows. The two
 * sidebars have a size, a visibility and a list of open panels. The whole state serializes
 * to the session file (docs/formats.md) and is saved as it changes. This module is the
 * model only; widgets are built from it in exhaust_ui.h and never hold layout state of their
 * own. All ids are positive; 0 means "none". */
#ifndef EXHAUST_WORKSPACE_H
#define EXHAUST_WORKSPACE_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef uint32_t ExId;
typedef struct ExWorkspace ExWorkspace;

typedef enum ExSplitDir { EX_SPLIT_HORIZONTAL, EX_SPLIT_VERTICAL } ExSplitDir; /* horizontal: side by side */
typedef enum ExNodeKind { EX_NODE_NONE = 0, EX_NODE_GROUP, EX_NODE_SPLIT } ExNodeKind;
typedef enum ExSide { EX_SIDE_LEFT, EX_SIDE_RIGHT } ExSide;

typedef struct ExTab {
    ExId id;
    ExId group;
    char *path;                /* vault-relative path; "" for a tab with no file (graph, empty) */
    char *view;                /* "note", "graph", "canvas", "base", "pdf", "image", "empty" */
    char *mode;                /* note editing mode: "live", "source", "reading" */
    int pinned, stacked;
    int cursor_line, cursor_column;
    float scroll_y;
    char *folds;               /* the header lines of the folded regions of its editor, as numbers separated by spaces ("" for none; W9) */
    char *fold_keys;           /* one 8-hex-digit word for each number of `folds`: the hash of that header line's text ("" for none; ISSUES 120 e) */
    char *callouts;            /* what the reader toggled in the callouts of its reading view: `c<key>` or `o<key>` words ("" for none; W9) */
    float reading_scroll;      /* where the reading view was scrolled to, in pixels (0: the top; ISSUES 120 i); the editor's scroll is scroll_y */
} ExTab;

ExWorkspace *ex_ws_create(void);   /* a main window with one empty group, both sidebars visible */
void ex_ws_free(ExWorkspace *ws);
unsigned long ex_ws_revision(const ExWorkspace *ws); /* grows with every change; the session saver watches it */
/* Grows only when the tree of panes or the tabs in it change (not for cursor and scroll positions,
 * sidebar sizes or split ratios); the widgets are rebuilt when it does. */
unsigned long ex_ws_layout_revision(const ExWorkspace *ws);
/* Grows when the whole state is replaced (ex_ws_deserialize): ids start again, so a widget kept for a tab id from before no longer belongs to that id. */
unsigned long ex_ws_epoch(const ExWorkspace *ws);

/* ---- windows ---- */
size_t ex_ws_window_count(const ExWorkspace *ws);
ExId ex_ws_window_at(const ExWorkspace *ws, size_t i);
ExId ex_ws_main_window(const ExWorkspace *ws);
ExId ex_ws_window_root(const ExWorkspace *ws, ExId window);
ExId ex_ws_window_of_node(const ExWorkspace *ws, ExId node);
void ex_ws_window_get_rect(const ExWorkspace *ws, ExId window, int *x, int *y, int *w, int *h, int *maximized);
void ex_ws_window_set_rect(ExWorkspace *ws, ExId window, int x, int y, int w, int h, int maximized);
/* Whether the rect was ever set with ex_ws_window_set_rect (the session's `placed`; ISSUES 52): the main window's default rect is not a place to restore. */
int ex_ws_window_placed(const ExWorkspace *ws, ExId window);
/* Moves a tab into a new pop-out window (in a group of its own). Returns the window, or 0. */
ExId ex_ws_popout(ExWorkspace *ws, ExId tab);
/* Closes a pop-out window; its tabs move to the active group of the main window. The main
 * window cannot be closed. Returns 0 on success. */
int ex_ws_close_window(ExWorkspace *ws, ExId window);

/* ---- nodes ---- */
ExNodeKind ex_ws_node_kind(const ExWorkspace *ws, ExId node);
ExId ex_ws_node_parent(const ExWorkspace *ws, ExId node);          /* 0 for a window's root */
ExSplitDir ex_ws_split_dir(const ExWorkspace *ws, ExId split);
size_t ex_ws_split_count(const ExWorkspace *ws, ExId split);
ExId ex_ws_split_child(const ExWorkspace *ws, ExId split, size_t i);
float ex_ws_split_ratio(const ExWorkspace *ws, ExId split, size_t i); /* shares that add up to 1 */
int ex_ws_set_ratio(ExWorkspace *ws, ExId split, size_t i, float ratio); /* gives child i this share, taking from i+1 */

/* ---- groups and tabs ---- */
size_t ex_ws_group_count(const ExWorkspace *ws);
size_t ex_ws_group_tab_count(const ExWorkspace *ws, ExId group);
ExId ex_ws_group_tab(const ExWorkspace *ws, ExId group, size_t i);
ExId ex_ws_group_active(const ExWorkspace *ws, ExId group);
ExId ex_ws_active_group(const ExWorkspace *ws);                    /* the group that has the focus */
int ex_ws_set_active_group(ExWorkspace *ws, ExId group);
const ExTab *ex_ws_tab(const ExWorkspace *ws, ExId tab);
size_t ex_ws_tab_count(const ExWorkspace *ws);
ExId ex_ws_tab_at(const ExWorkspace *ws, size_t i);

/* Opens a tab at the end of a group (after the pinned tabs) and makes it active; group 0 is the
 * active group of the main window. Returns the tab id, or 0. */
ExId ex_ws_new_tab(ExWorkspace *ws, ExId group, const char *path, const char *view);
/* Closes a tab. Its group goes away when it was the last tab and there is another group in the
 * window (a split with one child is replaced by the child); a pop-out window with no tab left closes. */
int ex_ws_close_tab(ExWorkspace *ws, ExId tab);
int ex_ws_activate(ExWorkspace *ws, ExId tab);
/* Moves a tab to a position in a group, which may be in another window. Pinned tabs stay in front. */
int ex_ws_move_tab(ExWorkspace *ws, ExId tab, ExId to_group, size_t index);
/* Splits a group: a new group is placed after (right or below) or before it. With move_tab != 0 that
 * tab moves into the new group (not allowed for the only tab of `group`); otherwise the new group is
 * empty. Returns the new group, or 0. */
ExId ex_ws_split(ExWorkspace *ws, ExId group, ExSplitDir dir, int after, ExId move_tab);
/* Closes every tab of a group and the group (the last group of the main window stays, empty). */
int ex_ws_close_group(ExWorkspace *ws, ExId group);
int ex_ws_set_pinned(ExWorkspace *ws, ExId tab, int pinned);
int ex_ws_set_stacked(ExWorkspace *ws, ExId tab, int stacked);
int ex_ws_set_tab_path(ExWorkspace *ws, ExId tab, const char *path, const char *view);  /* the tab shows another file */
int ex_ws_set_tab_state(ExWorkspace *ws, ExId tab, int cursor_line, int cursor_column, float scroll_y);
/* The folds and the callout state of a tab (W9, docs/formats.md *View state that stays*); NULL keeps the value. The strings are cleaned as they are read from a
 * session (see ex_ws_load): `folds` is at most 1000 whole numbers, `callouts` at most 256 words. Returns -1 for an unknown tab. */
int ex_ws_set_tab_view_state(ExWorkspace *ws, ExId tab, const char *folds, const char *callouts);
/* The keys of the folds (ISSUES 120 e, `fold_keys`): at most 1000 words of 8 lower-case hex digits; others are dropped. -1 for an unknown tab. */
int ex_ws_set_tab_fold_keys(ExWorkspace *ws, ExId tab, const char *keys);
/* Where the tab's reading view is scrolled to (ISSUES 120 i); a negative or non-finite value is 0. Returns -1 for an unknown tab. */
int ex_ws_set_tab_reading_scroll(ExWorkspace *ws, ExId tab, float y);
int ex_ws_set_tab_mode(ExWorkspace *ws, ExId tab, const char *mode);
/* Linked panes follow each other. */
int ex_ws_link_groups(ExWorkspace *ws, ExId a, ExId b);
int ex_ws_unlink_group(ExWorkspace *ws, ExId group);
size_t ex_ws_linked_count(const ExWorkspace *ws, ExId group);
ExId ex_ws_linked_group(const ExWorkspace *ws, ExId group, size_t i);
/* Finds an open tab for a file in the main window (or any window), 0 if none. */
ExId ex_ws_find_tab(const ExWorkspace *ws, const char *path);

/* ---- a group of tabs in a sidebar (sub-slice 5e) ----
 * The right sidebar can hold a group of tabs (notes, a graph) instead of its panels: the same ExGroup and ExTab as the panes of the main
 * window, in no window (it has no parent). It is created empty on the first call of ex_ws_side_group_ensure and stays for the life of the
 * workspace; the sidebar shows its tabs when it has some. ex_ws_new_tab and ex_ws_move_tab take its id like any other group. Only the right
 * side has one. Saved as `[layout] right_group` and its `[group.<id>]` section. */
ExId ex_ws_side_group(const ExWorkspace *ws, ExSide side);            /* 0 if there is none (yet) */
ExId ex_ws_side_group_ensure(ExWorkspace *ws, ExSide side);

/* ---- sidebars ---- */
int ex_ws_sidebar_visible(const ExWorkspace *ws, ExSide side);
/* A shown sidebar is never narrower than this (pixels at 100%): the strip of view buttons of the right sidebar is 186 px wide, and
 * narrower sidebars cut buttons off (found by the long_names test; it was 120). A sidebar dragged in below 60 px hides instead. */
#define EX_SIDEBAR_MIN_WIDTH 200
int ex_ws_sidebar_width(const ExWorkspace *ws, ExSide side);   /* pixels at 100% zoom; defaults 260 and 300 */
void ex_ws_set_sidebar(ExWorkspace *ws, ExSide side, int visible, int width);
size_t ex_ws_panel_count(const ExWorkspace *ws, ExSide side);
const char *ex_ws_panel(const ExWorkspace *ws, ExSide side, size_t i);
int ex_ws_open_panel(ExWorkspace *ws, ExSide side, const char *name);   /* adds it if not there */
int ex_ws_close_panel(ExWorkspace *ws, ExSide side, const char *name);

/* ---- the active search text (session.ini [search] text) ---- */
const char *ex_ws_search_text(const ExWorkspace *ws);       /* "" if none */
void ex_ws_set_search_text(ExWorkspace *ws, const char *text);

/* Keys of sections this version of the workspace does not model (the [graph] section of 5b): kept in the session file. Setting a key to its
 * present value changes nothing; any other change counts as a change of the session (so it is saved). */
const char *ex_ws_extra_get(const ExWorkspace *ws, const char *section, const char *key);   /* NULL if absent */
void ex_ws_extra_set(ExWorkspace *ws, const char *section, const char *key, const char *value);

/* ---- the history of a pane (sub-slice 5d) ----
 * Each pane (group) keeps the list of places it showed, newest last (at most EX_HISTORY_MAX), and where in it the pane is now. A place is a
 * note (with the cursor and scroll it had when the pane left it) or a view without a file (the graph). ex_ws_history_visit says what the pane
 * shows now: the same place as the current one changes nothing; a different one drops the places after the current one and is added at the
 * end. Back and forward move the position and return the place to show (NULL when there is none); the caller opens it and drops a place
 * that no longer exists with ex_ws_history_remove. The history is saved in the session. */
#define EX_HISTORY_MAX 50
typedef struct ExPlace { char *path; char *view; int line, column; float scroll; char *folds, *fold_keys; } ExPlace;
void ex_ws_history_visit(ExWorkspace *ws, ExId group, const char *path, const char *view);
/* Keeps what the pane shows of its current place up to date (ISSUES 120 f): the cursor, the scroll and the folds (`folds` and `fold_keys` as a tab's,
 * cleaned the same way; NULL is ""), so that back and forward come back to them. Changes nothing unless path and view are the current place's. */
void ex_ws_history_keep(ExWorkspace *ws, ExId group, const char *path, const char *view, int line, int column, float scroll, const char *folds, const char *fold_keys);
size_t ex_ws_history_count(const ExWorkspace *ws, ExId group);
int ex_ws_history_pos(const ExWorkspace *ws, ExId group);                    /* -1 when the history is empty */
const ExPlace *ex_ws_history_place(const ExWorkspace *ws, ExId group, size_t i);
int ex_ws_history_can(const ExWorkspace *ws, ExId group, int dir);            /* dir -1 back, +1 forward */
const ExPlace *ex_ws_history_go(ExWorkspace *ws, ExId group, int dir);
void ex_ws_history_remove(ExWorkspace *ws, ExId group, size_t i);
/* Back or forward to the nearest place that exists: exists(place, user) says so; the places before it that do not are dropped from the
 * history. Returns the place the pane now has (NULL: none, and the history keeps its position). */
const ExPlace *ex_ws_history_go_valid(ExWorkspace *ws, ExId group, int dir, int (*exists)(const ExPlace *place, void *user), void *user);

/* ---- the session file ---- */
char *ex_ws_serialize(const ExWorkspace *ws, size_t *len);          /* session.ini text, malloc'ed */
/* Replaces the state with the text's. Keeps unknown sections and keys for writing back. Bad or
 * missing parts fall back to defaults (an old file without a layout tree gives one group). */
int ex_ws_deserialize(ExWorkspace *ws, const char *text, size_t len);

#ifdef __cplusplus
}
#endif
#endif
