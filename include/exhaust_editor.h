/* The editor widget: draws and edits an ExDoc. It handles text input, keys and
 * the mouse as plain data (no SDL types), so tests drive it with scripted input.
 * Colors come from a theme; it holds no color of its own.
 *
 * Lines are not wrapped yet (soft wrap arrives with the Markdown editor in 3b).
 * Selections inside right-to-left text are drawn as one block from the start to
 * the end position. */
#ifndef EXHAUST_EDITOR_H
#define EXHAUST_EDITOR_H

#include <stdint.h>
#include "exhaust_buffer.h"
#include "exhaust_render.h"
#include "exhaust_theme.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum ExKey {
    EX_KEY_NONE = 0,
    EX_KEY_LEFT, EX_KEY_RIGHT, EX_KEY_UP, EX_KEY_DOWN,
    EX_KEY_HOME, EX_KEY_END, EX_KEY_PAGE_UP, EX_KEY_PAGE_DOWN,
    EX_KEY_BACKSPACE, EX_KEY_DELETE, EX_KEY_ENTER, EX_KEY_SPACE, EX_KEY_TAB, EX_KEY_ESCAPE,
    EX_KEY_A, EX_KEY_B, EX_KEY_C, EX_KEY_I, EX_KEY_K, EX_KEY_V, EX_KEY_X, EX_KEY_Y, EX_KEY_Z,
    EX_KEY_F                                  /* the PDF viewer's search (6c-iv); the editor's find is a command, not a key of the editor */
} ExKey;

/* Modifiers. PRIMARY is Ctrl on Windows and Linux and Cmd on macOS. */
enum { EX_MOD_SHIFT = 1, EX_MOD_PRIMARY = 2, EX_MOD_ALT = 4,
       EX_MOD_CTRL = 8 };   /* the Control key on macOS, where PRIMARY is Cmd and ALT is Option; never set elsewhere */

/* What a key press does in the text (the default editing shortcuts in docs/formats.md). Moves and selection
 * changes carry `extend`: the Shift key keeps the anchor. Copy and cut with nothing selected act on the
 * current line (a paragraph is one line of the note). */
typedef enum ExEditAction {
    EX_ACT_NONE = 0,
    EX_ACT_COPY, EX_ACT_CUT, EX_ACT_PASTE, EX_ACT_PASTE_PLAIN, EX_ACT_UNDO, EX_ACT_REDO,
    EX_ACT_DELETE_BACK, EX_ACT_DELETE_FORWARD, EX_ACT_DELETE_WORD_BACK, EX_ACT_DELETE_WORD_FORWARD,
    EX_ACT_DELETE_TO_LINE_START, EX_ACT_DELETE_TO_LINE_END, EX_ACT_DELETE_LINE,
    EX_ACT_LEFT, EX_ACT_RIGHT, EX_ACT_WORD_LEFT, EX_ACT_WORD_RIGHT, EX_ACT_LINE_START, EX_ACT_LINE_END,
    EX_ACT_UP, EX_ACT_DOWN, EX_ACT_DOC_START, EX_ACT_DOC_END, EX_ACT_PAGE_UP, EX_ACT_PAGE_DOWN,
    EX_ACT_SELECT_ALL, EX_ACT_SIMPLIFY, EX_ACT_NEWLINE, EX_ACT_TAB, EX_ACT_BACKTAB,
    EX_ACT_BOLD, EX_ACT_ITALIC, EX_ACT_ADD_CURSOR_ABOVE, EX_ACT_ADD_CURSOR_BELOW,
    EX_ACT_COUNT
} ExEditAction;
const char *ex_edit_action_name(ExEditAction a);
/* The action of a key press on Windows and Linux (mac == 0) or on macOS (mac != 0); returns 0 if the key is not
 * an editing key there. *extend is set for moves that extend the selection. */
int ex_edit_action_for(ExKey key, int mods, int mac, ExEditAction *action, int *extend);

typedef enum ExMouse { EX_MOUSE_DOWN, EX_MOUSE_DRAG, EX_MOUSE_UP } ExMouse;

typedef struct ExClipboard {
    char *(*get)(void *user);              /* malloc'ed text or NULL */
    void (*set)(void *user, const char *); /* copies the text */
    void *user;
    int (*has)(void *user);                /* is there anything to paste (text, formatted text or a picture)? NULL: assume there is (the context menu leaves Paste out when not) */
} ExClipboard;

typedef struct ExEditor ExEditor;

/* How the text is shown. PLAIN is one font and one color (what fields and diffs use). SOURCE shows the
 * Markdown unchanged, with its syntax in quieter colors and headings, code and links styled. LIVE
 * (live preview) also hides the syntax of every construct the cursor is not in and shows bullets,
 * checkboxes and quote bars in its place; math, embeds, images and tables stay as source until they
 * have renderers. The text itself is never changed by the mode. */
typedef enum ExEditorMode { EX_EDITOR_PLAIN, EX_EDITOR_SOURCE, EX_EDITOR_LIVE } ExEditorMode;

/* The editor edits doc but does not own it. */
ExEditor *ex_editor_create(ExDoc *doc);
void ex_editor_free(ExEditor *e);
ExDoc *ex_editor_doc(ExEditor *e);
/* Shows another document (not owned). Selections of the old one are forgotten. */
void ex_editor_set_doc(ExEditor *e, ExDoc *doc);
/* A read-only editor moves, selects and copies but ignores every change. Until notes
 * are saved (sub-slice 2b) the demo window opens real files this way, so typed text
 * can never be lost. */
void ex_editor_set_readonly(ExEditor *e, int readonly);
int ex_editor_readonly(const ExEditor *e);

/* Defaults to the operating system clipboard. */
void ex_editor_set_clipboard(ExEditor *e, const ExClipboard *cb);
int ex_editor_can_paste(ExEditor *e);                       /* the clipboard has something to paste (see ExClipboard.has) */
/* Called when paste finds no text on the clipboard (docs/formats.md, "Dropping files into a note": pasting a picture). May be NULL. */
void ex_editor_set_paste_hook(ExEditor *e, int (*fn)(void *user), void *user);

/* The setting paste_html_as_markdown: when a plain paste (not Paste without formatting) finds that the clipboard holds a web page or other formatted text, the
 * application's function turns it into Markdown (malloc'ed; NULL to paste the plain text as usual) and that is pasted instead. NULL turns it off. */
void ex_editor_set_html_paste(ExEditor *e, char *(*fn)(void *user), void *user);

/* Font and metrics. size is at 100% zoom, line_height_pct is the theme's
 * line_height token. The renderer supplies the scale. */
void ex_editor_set_font(ExEditor *e, ExFont *font, float size, int line_height_pct);
/* Placement of the text area in pixels. The editor scrolls inside it. */
void ex_editor_set_viewport(ExEditor *e, float x, float y, float w, float h);

/* Input. */
void ex_editor_text_input(ExEditor *e, const char *utf8, size_t len);
void ex_editor_set_composition(ExEditor *e, const char *utf8); /* IME text not yet committed; "" clears */
const char *ex_editor_composition(const ExEditor *e);          /* what the input method is composing now ("" for nothing; the tests) */
void ex_editor_key(ExEditor *e, ExRenderer *r, ExKey key, int mods);
/* clicks counts rapid presses at the same place: 1, 2 (word), 3 (line). */
void ex_editor_mouse(ExEditor *e, ExRenderer *r, ExMouse kind, float x, float y, int mods, int clicks);
void ex_editor_scroll(ExEditor *e, float dy_pixels);
/* Faint text shown while the note is empty (not in plain fields); "" for none. */
/* The widget's whole horizontal extent (the viewport may be a narrower column inside it): where the scroll bar stands, and the strip at its right edge that takes it. */
void ex_editor_set_frame(ExEditor *e, float x, float w);
void ex_editor_set_placeholder(ExEditor *e, const char *text);
int ex_editor_placeholder_visible(const ExEditor *e);
void ex_editor_scroll_smooth(ExEditor *e, float dy_pixels);   /* the wheel: eases towards the place over a few frames (asks for them with ex_ui_request_frame) */

/* Rectangular selection: one selection on every line from the line at (ax, ay) to the line at (x, y) (window pixels),
 * each covering the same horizontal span (shorter lines get a caret at their end). Mouse: drag with Alt+Shift held. */
void ex_editor_rect_select(ExEditor *e, ExRenderer *r, float ax, float ay, float x, float y);

/* The slash menu (sub-slice 3d): when a menu is set, typing "/" at the start of a line or after a space opens a list of
 * editor commands under the caret; what is typed after the slash narrows it (fuzzy), Up and Down move, Enter or Tab or a
 * click removes the "/..." and runs the command, Escape or a space closes it. NULL turns it off (not owned). */
struct ExSlashMenu;
void ex_editor_set_slash(ExEditor *e, struct ExSlashMenu *menu);
int ex_editor_slash_open(const ExEditor *e);

/* Link suggestions (sub-slice 4c): typing "[[" opens a list of notes under the caret; what is typed after it narrows the list
 * (the application's function decides how: names, aliases, "Note#" for headings, "Note#^" for blocks). Up and Down move, Enter
 * or Tab or a click inserts the item and closes the brackets, Escape, "]" or "|" or a line break closes the list. NULL: off.
 * Typing "](" (after a Markdown link's text) opens the same list for the address: the function is called with the query prefixed by the
 * character '\x02' and answers with paths from the vault; accepting inserts the path and ")". */
/* An item of the list after `[[` or `](`. `insert` is what goes between the brackets (or after the parenthesis) as it stands; `kind` says what the item names so the application can write the link the
 * way the settings ask when it is chosen (W8): 0 nothing more (`insert` is used), 1 a link to the file `path` (with `sub`: "#Heading" or "#^id", and `alias`, which may be empty), 2 the destination of a
 * Markdown link to `path`, 3 a heading or block (`sub`) of the very note being written (`[[#Heading]]`, or `[Heading](#Heading)` with wikilinks off). */
typedef struct ExLinkSuggestion { char label[160]; char insert[420]; char detail[64]; int kind; char path[300]; char sub[160]; char alias[120]; } ExLinkSuggestion;
typedef size_t (*ExLinkSuggestFn)(void *user, const char *query, ExLinkSuggestion *out, size_t max);
/* Called once, when the user chooses an item with a kind: writes into `out` the text that replaces what was typed, and sets *whole to 1 when it is a whole link that also replaces the two brackets
 * already typed (a Markdown link written in place of `[[`), or to 0 when it goes between the brackets (a wikilink's inside) or after `](` (a destination). Returns 0 to use `insert`. */
typedef int (*ExLinkFormatFn)(void *user, const ExLinkSuggestion *item, char *out, size_t cap, int *whole);
void ex_editor_set_link_format(ExEditor *e, ExLinkFormatFn fn, void *user);
void ex_editor_set_link_suggest(ExEditor *e, ExLinkSuggestFn fn, void *user);
int ex_editor_link_suggest_open(const ExEditor *e);
/* The target of the wikilink or Markdown link at a window position, for the page preview: path part, heading and block (each may
 * be empty). Returns 1 if there is a link there. */
/* Ctrl (Command on a Mac) and click on a link in the text: the application follows it, or creates the note it names. A plain
 * click only places the caret. target, heading and block are as in ex_editor_link_at. */
typedef void (*ExEditorLinkClickFn)(void *user, const char *target, const char *heading, const char *block);
void ex_editor_set_link_click(ExEditor *e, ExEditorLinkClickFn fn, void *user);
int ex_editor_link_at(ExEditor *e, ExRenderer *r, float x, float y, char *target, size_t tcap, char *heading, size_t hcap, char *block, size_t bcap);

/* Spell check: words the checker does not know get a wavy line under them in source mode and live preview (not in code,
 * math, links' addresses, tags, front matter, HTML or the word the caret is in). NULL turns it off; the checker is not owned.
 * Call ex_editor_spell_changed after words were added to it. */
struct ExSpell;
void ex_editor_set_spell(ExEditor *e, struct ExSpell *spell);
void ex_editor_spell_changed(ExEditor *e);
/* The word around the primary caret (letters and inner apostrophes and hyphens), as a byte range; 0 if the caret is not in one. */
int ex_editor_word_at_caret(ExEditor *e, size_t *start, size_t *end);

/* What the context menu (W3) needs to know about a point of the text. pointer = 1: (x, y) is a window position (a right click); the
 * selection is kept if the point is inside it, else it becomes a caret there (so the menu is about the place that was clicked). pointer = 0:
 * the primary caret is the place and nothing moves. Fills in the selection, read-only, the misspelled word there (spell check on, the places the wavy
 * line shows) and the link there (as ex_editor_link_at; none in a plain field). Returns 1 when e can be asked. */
typedef struct ExEditorContext {
    int has_selection, readonly;
    int misspelled; size_t word_start, word_end; char word[64];
    int has_link; char target[300], heading[160], block[120];
} ExEditorContext;
int ex_editor_context_at(ExEditor *e, ExRenderer *r, float x, float y, int pointer, ExEditorContext *c);

/* Find matches: the editor draws every match of `find` (not owned; NULL clears) in the highlight color. */
struct ExFind;
void ex_editor_set_find(ExEditor *e, struct ExFind *find);
/* Selects [a, b) (a is the anchor), scrolls to show it and opens folds that hide it. */
void ex_editor_select(ExEditor *e, ExRenderer *r, size_t a, size_t b);

/* Text of the selections, joined with line breaks; malloc'ed. */
char *ex_editor_selected_text(ExEditor *e, size_t *len);

/* Drawing. focused shows the carets; blink_on lets the caller blink them. */
void ex_editor_draw(ExEditor *e, ExRenderer *r, const ExTheme *t, int focused, int blink_on);

/* Geometry for tests and for placing the IME candidate window: the caret of the
 * primary selection in pixels (window coordinates), after the last draw or layout. */
void ex_editor_caret_rect(ExEditor *e, ExRenderer *r, float *x, float *y, float *w, float *h);
/* Where the character at a byte offset is drawn: its left edge, the top of its row, the row's height (for QA scripts). */
void ex_editor_offset_point(ExEditor *e, ExRenderer *r, size_t off, float *x, float *y, float *h);
float ex_editor_scroll_y(const ExEditor *e);
/* A header of this height (pixels) sits above the first row and scrolls with the text (the inline title): the scroll position counts it. */
void ex_editor_set_head(ExEditor *e, float px);
/* Pixels from an editor's left edge to its text. */
int ex_editor_text_inset(ExRenderer *r);
void ex_editor_set_mode(ExEditor *e, ExEditorMode mode);
/* Rendered blocks in live preview (needs soft wrap): a table, a $$ equation, a Mermaid diagram, a picture or embed on a line of its own and the properties are drawn as the
 * reading view draws them while no caret or selection end is in them, and show their source while one is. properties: 0 draws the front matter as a table of its properties, 1 hides it, 2 leaves it as text (the setting
 * properties_in_document: visible, hidden, source). The media is what the reading view needs to draw pictures (the application's own, as for the reading views). */
struct ExReadingMedia;
/* Headings of levels 1 to 3 take a blank row above their text in live preview (with soft wrap), so their large letters have air; the note editors turn it on. */
void ex_editor_set_heading_air(ExEditor *e, int on);
void ex_editor_set_blocks(ExEditor *e, int on, int properties);
void ex_editor_set_block_media(ExEditor *e, const struct ExReadingMedia *m);
/* A click on a link or a card (a picture's link, an audio or video or PDF embed) inside a drawn block is handed to fn as the reading view hands it: the kind of link (an ExRSpanKind) and its target. */
void ex_editor_set_block_link(ExEditor *e, void (*fn)(int kind, const char *target, void *user), void *user);
/* Editing the drawn properties in place (W6b, docs/formats.md "Editing the properties where they are drawn (W6)"). The hook gives the vault's type of a property name (an
 * ExPropType, or -1 if the vault has none), asked once for each text of the properties. A box is open while a value (or the name of a new property) is being edited. */
void ex_editor_set_prop_type_hook(ExEditor *e, int (*fn)(void *user, const char *name), void *user);
/* What the vault already uses, for the box of a property (W6e): kind 0 the names (query: what is typed; skip: the names the note has), 1 the values of `name` (skip: the items
 * a list has), 2 the type of `name` (out[0].type; 0 hits if the vault does not use the name), 3 a value the box has just written (query: the value, a list's items one a line;
 * nskip: the type + 1; nothing is returned), so it is offered at once (ISSUES 114 a). Answered from memory: the box asks again every frame it is drawn. */
struct ExPropHit;
typedef size_t (*ExPropSuggestFn)(void *user, int kind, const char *name, const char *query, const char *const *skip, size_t nskip, struct ExPropHit *out, size_t max);
void ex_editor_set_prop_suggest(ExEditor *e, ExPropSuggestFn fn, void *user);
/* [editor] property_suggestions (ISSUES 114 f): 0 and the box of a property offers no names or values (the vault's types are still used). On by default. */
void ex_editor_set_prop_suggestions(ExEditor *e, int on);
/* The suggestions under the open box: how many, which is chosen (-1 none), and suggestion i's text and rectangle in window pixels as the last draw placed it. */
size_t ex_editor_prop_hit_count(const ExEditor *e);
int ex_editor_prop_hit_selected(const ExEditor *e);
int ex_editor_prop_hit(const ExEditor *e, size_t i, char *label, size_t cap, float *x, float *y, float *w, float *h);
int ex_editor_prop_box_open(const ExEditor *e);
void ex_editor_prop_box_commit(ExEditor *e);                       /* writes what is in the open box and closes it (a note is closing) */
/* The chips of a list's box (W6c): how many, and chip i's text and rectangle in window pixels as the last draw placed it. */
struct ExCalendar;
/* The calendar under the box of a date or date and time property (W6d), or NULL: read it with the functions of include/exhaust_calendar.h. */
const struct ExCalendar *ex_editor_prop_calendar(const ExEditor *e);
/* The pointer moved with no button (inside 0: it is not over this editor): the open calendar lights what it is over. 1 if a frame must be drawn (ISSUES 110 c). */
int ex_editor_pointer_moved(ExEditor *e, float x, float y, int inside);
size_t ex_editor_prop_chip_count(const ExEditor *e);
int ex_editor_prop_chip(const ExEditor *e, size_t i, char *text, size_t cap, float *x, float *y, float *w, float *h);
size_t ex_editor_prop_box_text(const ExEditor *e, char *out, size_t cap);
/* A cell of the drawn properties (row; column 0 the key, 1 the value; the row after the last property is the Add row), in window pixels as the last draw placed it. */
int ex_editor_prop_cell(ExEditor *e, ExRenderer *r, size_t row, int col, float *x, float *y, float *w, float *h);
size_t ex_editor_block_count(ExEditor *e);       /* blocks the text has (tests) */
size_t ex_editor_blocks_drawn(ExEditor *e);      /* of them, drawn as a picture now */
/* The settings line_numbers (numbers left of the text) and indent_guides (a thin line for each level of indentation). Off by default; plain fields never show them. */
void ex_editor_set_display(ExEditor *e, int line_numbers, int indent_guides);
/* The room the line numbers take left of the text, in pixels (0 when they are off or in a plain field). The inline title above the text is moved right by as much, so it starts where the text does. */
int ex_editor_numbers_inset(ExEditor *e, ExRenderer *r);
/* The day weeks start on in the calendar under a date's box (the setting [general] first_day_of_week): 0 Sunday to 6 Saturday. Takes effect at once, also on a calendar that is open. */
void ex_editor_set_week_start(ExEditor *e, int weekday);
/* Counts of the work an editor has done since it was made, for the tests that check what a frame costs (counts, not clocks: a clock is a runner's, a count is ours).
 * layouts_built: lines laid out and shaped (source mode and live preview); layout_hits: layouts taken from the cache instead; prefix_runs: times the rows of the whole
 * note were added up (the work of that grows with the note); wrap_lines: lines cut into rows; estimates: rows guessed for a line not measured (two lookups in the text each). */
typedef struct ExEditorStats { unsigned long layouts_built, layout_hits, prefix_runs, wrap_lines, estimates, wrap_hits; } ExEditorStats;   /* wrap_hits: lines whose rows came from the wrap cache */
void ex_editor_stats(const ExEditor *e, ExEditorStats *out);
/* Soft wrap: a long line continues on the next row at the width of the viewport (default off; the note editors turn it on). */
void ex_editor_set_wrap(ExEditor *e, int on);
float ex_editor_text_room(const ExEditor *e, ExRenderer *r);   /* the width a row of text has (the viewport less its padding), 0 before the first layout */
float ex_editor_content_height(ExEditor *e, ExRenderer *r);     /* pixels of all the rows; for fields that grow with their text */
ExEditorMode ex_editor_mode(const ExEditor *e);
/* Does an action as if its key had been pressed (the commands use it for adding cursors). */
void ex_editor_perform(ExEditor *e, ExRenderer *r, ExEditAction act, int extend);
/* The text a line shows in the current mode (hidden syntax left out, stand-ins written as the characters they
 * look like: a bullet, a box), for tests and for screen readers. Returns the length. */
size_t ex_editor_line_display(ExEditor *e, ExRenderer *r, size_t line, char *out, size_t cap);
/* The Markdown tokens of the document as the editor last saw them (NULL in plain mode). */
const struct ExMd *ex_editor_tokens(ExEditor *e);
/* Text formatting commands (the editor commands of the command registry, sub-slice 3d). Each one acts on every
 * selection, is one undo step and returns through ex_doc_format 1 if the text changed. Inline toggles wrap the selection
 * (or put the markers around the caret) or take the markers off when they are already there; line commands act on every
 * line the selections touch. */
typedef enum ExFormat {
    EX_FMT_BOLD, EX_FMT_ITALIC, EX_FMT_STRIKE, EX_FMT_HIGHLIGHT, EX_FMT_CODE, EX_FMT_INLINE_MATH, EX_FMT_COMMENT,
    EX_FMT_HEADING_CYCLE,                      /* none, 1, 2 ... 6, none */
    EX_FMT_HEADING_1, EX_FMT_HEADING_2, EX_FMT_HEADING_3, EX_FMT_HEADING_4, EX_FMT_HEADING_5, EX_FMT_HEADING_6,   /* again on the same level: off */
    EX_FMT_REMOVE_HEADING,
    EX_FMT_BULLET, EX_FMT_NUMBERED, EX_FMT_QUOTE, EX_FMT_CHECKBOX_STATUS, EX_FMT_CYCLE_BULLET_CHECKBOX,
    EX_FMT_INDENT, EX_FMT_UNINDENT, EX_FMT_MOVE_LINE_UP, EX_FMT_MOVE_LINE_DOWN, EX_FMT_DELETE_PARAGRAPH,
    EX_FMT_HR, EX_FMT_CODE_BLOCK, EX_FMT_CALLOUT, EX_FMT_MATH_BLOCK, EX_FMT_TABLE, EX_FMT_FOOTNOTE,
    EX_FMT_MD_LINK, EX_FMT_INTERNAL_LINK, EX_FMT_EMBED, EX_FMT_TAG, EX_FMT_CLEAR,
    EX_FMT_BASE,                                                    /* a new base block (6b-iii): a fenced `base` block with one table view */
    EX_FMT_MD_EMBED,                                                /* ![](): Add embed when use_wikilinks is off (ISSUES 119 d) */
    EX_FMT_COUNT
} ExFormat;
typedef struct ExFormatOptions { int use_tabs; int indent_width; } ExFormatOptions;   /* the settings indent_with_tabs and indent_width */
int ex_doc_format(ExDoc *d, ExFormat f, const ExFormatOptions *opt);
void ex_editor_format(ExEditor *e, ExFormat f);
void ex_editor_set_indent(ExEditor *e, int use_tabs, int indent_width);

/* Typing helpers (docs/formats.md, "Typing helpers: smart lists and auto-pairing"). Each works on the one selection of a document and returns 1 if it
 * changed the text or the caret, 0 if the key should type as usual. in_literal: the caret is in front matter, fenced code, math, a comment or an
 * HTML block, where Markdown has no meaning. */
typedef struct ExSmartOptions { int lists; int brackets; int markdown; int links; } ExSmartOptions;   /* the settings smart_lists, auto_pair_brackets, auto_pair_markdown, paste_url_on_selection */
size_t ex_line_hang_prefix(const char *line, size_t len);   /* the column where a quote's or list item's text starts, 0 for other lines */
/* Numbered lists (W4; docs/formats.md, "Typing helpers", *Renumbering*). ex_doc_list_probe describes the numbered item on a line (0 if there is
 * none); ex_doc_list_removed is called after an edit took that item out of its list, with the line the item's successor is on now: the items
 * after it that were consecutive count on. Both are used by the editor around *Delete line*. The changes join the undo step of the edit
 * (ex_doc_amend). ex_doc_smart_tab is Tab (outdent 0) and Shift+Tab (outdent 1) on list items through ex_doc_format, and also renumbers
 * when exactly one numbered item moved. Each returns 1 if it changed the text. */
typedef struct ExListMark { char quote[64]; size_t qn, indent; char delim; unsigned long n; int numbered; } ExListMark;
int ex_doc_list_probe(const ExDoc *d, size_t line, ExListMark *m);
int ex_doc_list_removed(ExDoc *d, size_t line, const ExListMark *m);
int ex_doc_smart_tab(ExDoc *d, int outdent, const ExFormatOptions *fmt);
/* A click on a task box (GitHub issue 7). ex_doc_toggle_task_at flips the box whose `[` is at the offset; ex_doc_toggle_task flips the index-th box of the text
 * (0, 1, 2 ... in text order) if its state is the one `expect` says (1 open, 2 done, 0 any). Only the state byte changes, as one undo step. Both return 1 if they changed it. */
int ex_doc_toggle_task_at(ExDoc *d, size_t box);
int ex_doc_toggle_task(ExDoc *d, size_t index, int expect);
/* The cells of one line of a Markdown table (W5, the drawn table's cells): for each cell, s..e its text without the blanks around it and from..to everything that
 * can be typed in it, between the pipe before it (or the start of the line) and the pipe after it (or the end of the line). Returns the number of cells (at most
 * max), or -1 if the line is not a table row, is longer than 4,000 bytes or has more than max cells. *is_delim_row is set when every cell is dashes (the delimiter row). */
typedef struct ExTableCell { size_t s, e, from, to; } ExTableCell;
int ex_table_row(const ExBuffer *b, size_t line, ExTableCell *out, size_t max, int *is_delim_row);
int ex_doc_smart_enter(ExDoc *d, int in_literal);
int ex_doc_smart_type(ExDoc *d, const char *text, size_t len, const ExSmartOptions *o, int in_literal);
int ex_doc_smart_backspace(ExDoc *d, const ExSmartOptions *o, int in_literal);
/* Turns them on for this editor (all off by default; plain fields never use them). */
void ex_editor_set_smart(ExEditor *e, const ExSmartOptions *o);

/* Table editing (sub-slice 5f): the table.* commands. Each works on the Markdown table the primary caret is in, is one text edit (one undo
 * step) that touches only the table's lines, and puts the caret in the cell it concerns. ex_doc_table returns 1 if the text changed (0 when
 * there is no table at the caret, the command does not apply, or it would change nothing); ex_doc_table_can says whether the command applies
 * here (a caret in a table; not the header or delimiter row for the row commands, not the first column for move left, ...). */
typedef enum ExTableCmd {
    EX_TBL_COL_LEFT, EX_TBL_COL_RIGHT, EX_TBL_ROW_ABOVE, EX_TBL_ROW_BELOW,
    EX_TBL_ALIGN_LEFT, EX_TBL_ALIGN_CENTER, EX_TBL_ALIGN_RIGHT,
    EX_TBL_DEL_COL, EX_TBL_DEL_ROW, EX_TBL_DUP_COL, EX_TBL_DUP_ROW,
    EX_TBL_MOVE_COL_LEFT, EX_TBL_MOVE_COL_RIGHT, EX_TBL_MOVE_ROW_DOWN, EX_TBL_MOVE_ROW_UP,
    EX_TBL_COUNT
} ExTableCmd;
int ex_doc_table(ExDoc *d, ExTableCmd c);
int ex_doc_table_can(ExDoc *d, ExTableCmd c);
void ex_editor_table(ExEditor *e, ExTableCmd c);
int ex_editor_table_can(ExEditor *e, ExTableCmd c);

/* Folding of headings and list items (sub-slice 3c), in source mode and live preview. A heading folds the lines up to
 * the next heading of the same or a higher level, a list item its continuation lines and nested items. Folds are a
 * view of the text: the text is never changed, a caret that lands in hidden text opens the fold, and the folded
 * regions follow the edits (a region that no longer exists is shown again). They are not saved in the session. */
typedef enum ExFoldCmd { EX_FOLD_ALL, EX_FOLD_UNFOLD_ALL, EX_FOLD_MORE, EX_FOLD_LESS, EX_FOLD_TOGGLE_LINE } ExFoldCmd;
/* Which kinds of regions can be folded (the settings editor.fold_heading and editor.fold_indent). */
void ex_editor_set_folding(ExEditor *e, int headings, int lists);
/* MORE folds the regions of the deepest level that are shown and open; LESS opens the shallowest folded level. */
void ex_editor_fold(ExEditor *e, ExFoldCmd cmd);
size_t ex_editor_fold_count(ExEditor *e);      /* folded regions that hide something now */
size_t ex_editor_region_count(ExEditor *e);    /* regions that could be folded */
/* The header lines (from 0, ascending) of the folded regions, for the session (W9). Writes at most `cap` to `out` and returns how many there are; -1 when this editor
 * does not fold (a plain field, or both `fold_heading` and `fold_indent` off), so the caller keeps what it saved. */
long ex_editor_folded_lines(ExEditor *e, size_t *out, size_t cap);
/* Folds the regions whose header lines are given and no other (the editor's folds are replaced); a line that is not the header of a region is ignored. Returns how many
 * were folded. Call it after the mode is set; a caret inside a folded region opens it at the next sync, as typing there does. */
size_t ex_editor_set_folded_lines(ExEditor *e, const size_t *lines, size_t n);
/* The key of each of `n` lines (ISSUES 120 e): the FNV-1a hash of its text without the line break and trailing blanks; never 0. A line past the end is 0. */
void ex_editor_line_keys(ExEditor *e, const size_t *lines, uint32_t *keys, size_t n);
/* As ex_editor_set_folded_lines, each header also known by its key (0: none): a saved line that no longer holds that text folds the header that does (the nearest),
 * and a key no header has falls back to the line. */
size_t ex_editor_set_folded_lines_keyed(ExEditor *e, const size_t *lines, const uint32_t *keys, size_t n);
int ex_editor_line_hidden(ExEditor *e, size_t line);
size_t ex_editor_row_count(ExEditor *e);       /* lines shown: all lines minus the hidden ones */
size_t ex_editor_row_of_line(ExEditor *e, size_t line);
/* Folds or opens the region whose header is this line; 0 if the line is not a header. */
int ex_editor_toggle_fold_at_line(ExEditor *e, size_t line);

/* The primary caret as a line and the byte offset in that line (both 0-based), and the scroll
 * position, for the session file. Setting clamps to the text and never lands inside a character:
 * a note that changed since the session was saved still opens near the same place. */
void ex_editor_get_state(const ExEditor *e, int *line, int *column, float *scroll_y);
void ex_editor_set_state(ExEditor *e, int line, int column, float scroll_y);
/* Text dropped at a window position: the caret goes there, then the text is typed (one undo step).
 * A read-only editor ignores it. */
void ex_editor_drop_text(ExEditor *e, ExRenderer *r, float x, float y, const char *utf8, size_t len);

#ifdef __cplusplus
}
#endif
#endif
