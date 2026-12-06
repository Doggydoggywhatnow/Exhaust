/* The pane area: turns a workspace (exhaust_workspace.h) into widgets: for each group a strip of
 * tabs above the content of the active tab, and splits with draggable dividers. The workspace is
 * the single source of truth; this module only reads it, rebuilds the widgets when its layout
 * changes, and turns mouse input (clicking and dragging tabs, dragging dividers, drops from the
 * desktop) into workspace operations. What a tab shows is up to the application (hooks). */
#ifndef EXHAUST_PANES_H
#define EXHAUST_PANES_H

#include "exhaust_ui.h"
#include "exhaust_workspace.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct ExPanes ExPanes;

typedef struct ExPanesHooks {
    /* The widget that shows a tab's view. It is created when the tab first becomes visible and kept
     * (with its scroll position and cursor) until the tab closes. */
    ExWidget *(*make_content)(ExPanes *p, const ExTab *tab, void *user);
    /* Called when a tab is gone; the application releases what the content stood for. The widget is
     * freed afterwards by this module. May be NULL. */
    void (*content_closed)(ExPanes *p, ExId tab, ExWidget *content, void *user);
    /* A tab was activated by the user, or its pane got the focus. May be NULL. */
    void (*tab_shown)(ExPanes *p, ExId tab, void *user);
    /* The user asked to close a tab (its close button). Return 0 to refuse. NULL means allowed. */
    int (*close_tab)(ExPanes *p, ExId tab, void *user);
    /* The "+" button of a pane. May be NULL (the button is then not shown). */
    void (*new_tab)(ExPanes *p, ExId group, void *user);
    /* A file was dropped on a pane; return 1 if it was used. */
    int (*drop_file)(ExPanes *p, ExId group, const char *path, void *user);
    /* A file was dropped on the text of a note open for editing (the editor widget, at a window position): the application copies it into the
     * vault and writes a link (docs/formats.md, "Dropping files into a note"). Return 1 if it was used; 0 passes the drop on to drop_file. May be NULL. */
    int (*drop_attach)(ExPanes *p, ExId group, const char *path, ExWidget *editor, float x, float y, void *user);
    /* A tab was dragged out of the window. May be NULL (the tab then stays where it was). */
    void (*popout)(ExPanes *p, ExId tab, void *user);
    /* The pane header (5d). Back (dir -1) and forward (dir +1) in the history of a pane; the reading switch of a pane's active tab; the
     * three-dot menu of a pane, at a window position. Each may be NULL (the button is then drawn but does nothing). */
    void (*navigate)(ExPanes *p, ExId group, int dir, void *user);
    void (*toggle_reading)(ExPanes *p, ExId group, void *user);
    void (*pane_menu)(ExPanes *p, ExId group, float x, float y, void *user);
    /* The chevron of a tab strip (W2): the list of every tab of the group, at a window position below the chevron. May be NULL (no chevron). */
    void (*tab_list)(ExPanes *p, ExId group, float x, float y, void *user);
} ExPanesHooks;

ExPanes *ex_panes_create(ExUi *ui, ExWorkspace *ws, const ExPanesHooks *hooks, void *user);
/* The panes of a pop-out window (7g): the panes of that workspace window in its own ExUi. The main window's panes are made with ex_panes_create. */
ExPanes *ex_panes_create_window(ExUi *ui, ExWorkspace *ws, const ExPanesHooks *hooks, void *user, ExId window);
/* Panes of different windows know each other (call it for the main panes and each pop-out's, both ways), so ex_panes_content and
 * ex_panes_replace_content find a tab's content in whichever window shows it. link 0 undoes it. */
void ex_panes_link(ExPanes *p, ExPanes *other, int link);
ExUi *ex_panes_ui(ExPanes *p);
void ex_panes_free(ExPanes *p);
/* The box that holds the panes of the main window; add it to the window layout. */
ExWidget *ex_panes_root(ExPanes *p);
/* The pane of the right sidebar's group of tabs (5e): a box that holds the strip, header and content of that group, or nothing when the
 * workspace has none. The application puts it in the right sidebar. It is built with the main panes, so tabs can be dragged between them. */
ExWidget *ex_panes_side_root(ExPanes *p);
/* Rebuilds the widgets if the workspace's layout changed and refreshes which pane is active.
 * Call once per frame, before layout. */
void ex_panes_update(ExPanes *p);
/* Swaps the content widget of a tab for another (reading mode instead of the editor, say) without telling the
 * application the tab closed. The old widget is freed. */
void ex_panes_replace_content(ExPanes *p, ExId tab, ExWidget *content);
/* The content widget of a tab if it has been created. */
ExWidget *ex_panes_content(ExPanes *p, ExId tab);
/* The tab whose tab button is, or holds, widget w (what the pointer is over); 0 if w is not part of a tab button (the close mark is not). For the right-click menu of a tab. */
ExId ex_panes_tab_of_widget(ExPanes *p, const ExWidget *w);
/* The pane (group) that is under a window position (after the last layout), or 0. */
ExId ex_panes_group_at(ExPanes *p, float x, float y);
/* Shows or hides the header strip of every pane (the setting [interface] show_tab_title_bar). Shown by default. */
void ex_panes_set_header_visible(ExPanes *p, int visible);
/* The header of a pane (for the tests): its buttons by name ("Navigate back", "Navigate forward", "Toggle reading view", "Pane menu"), its
 * title text and the strip itself. NULL if the pane or button is unknown. */
ExWidget *ex_panes_header(ExPanes *p, ExId group);
ExWidget *ex_panes_header_button(ExPanes *p, ExId group, const char *name);
const char *ex_panes_header_title(ExPanes *p, ExId group);
/* The text a tab shows in its tab strip. */
void ex_panes_tab_title(const ExTab *tab, char *out, size_t cap);

/* A sidebar: a box with the width and visibility the workspace holds for that side, around
 * `content`, with a grab area on its inner edge for resizing (the new width goes into the
 * workspace as it is dragged; a shown sidebar is never narrower than EX_SIDEBAR_MIN_WIDTH, and never wider than the window leaves room for).
 * Call ex_sidebar_sync before layout whenever the workspace may have changed. */
ExWidget *ex_sidebar_create(ExUi *ui, ExWorkspace *ws, ExSide side, ExWidget *content, const char *name);
/* The strip to put between the sidebar and the text (right of the left sidebar, left of the right one): dragging it resizes the
 * sidebar, as wide as the window allows (the text keeps 240 px; the other sidebar and the ribbon keep theirs). */
ExWidget *ex_sidebar_divider_create(ExWidget *sidebar);
/* The thin handle shown at the window's edge while the sidebar is hidden (right sidebar: add it as the last child of the row; left
 * sidebar: before the sidebar). Dragging a sidebar's divider in until it is under 60 px hides it, keeping its width; dragging this
 * handle out shows it again. */
ExWidget *ex_sidebar_edge_create(ExWidget *sidebar);
void ex_sidebar_sync(ExWidget *sidebar);
/* Widens the sidebar as far as the window allows, so the main text view between the sidebars is reduced to its handle. Returns the width
 * it had (pixels at 100%), to give back with ex_ws_set_sidebar. */
int ex_sidebar_fill(ExWidget *sidebar);

#ifdef __cplusplus
}
#endif
#endif
