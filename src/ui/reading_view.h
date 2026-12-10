#ifndef EXHAUST_READING_VIEW_H
#define EXHAUST_READING_VIEW_H

#include "exhaust_editor.h"
#include "exhaust_imagecache.h"
#include "exhaust_reading.h"
#include "exhaust_render.h"
#include "exhaust_text.h"
#include "exhaust_theme.h"

typedef struct ExReadingView ExReadingView;
void ex_ui_request_frame(void);   /* exhaust_ui.h: more to draw next frame */
typedef void (*ExReadingLinkFn)(ExRSpanKind kind, const char *target, void *user);

/* Embedded media (6c-v). A paragraph that is only `![[photo.png|640x480]]`, `![[song.flac]]`, `![[clip.mp4]]`, `![[f.pdf#page=3&height=400]]` or `![[x.canvas]]` (or a
 * Markdown image of a vault file) is drawn as the picture, or as a card with the file's name: a click on a card hands "path#fragment" to the link handler as an
 * EX_RSK_EMBED link (the application plays an audio file, or opens the file in a tab). The view only draws and finds what was clicked. */

void ex_readingview_set_media(ExReadingView *v, const ExReadingMedia *m);


ExReadingView *ex_readingview_create(const char *text, size_t len);
void ex_readingview_free(ExReadingView *v);
void ex_readingview_set_text(ExReadingView *v, const char *text, size_t len);
void ex_readingview_set_link_handler(ExReadingView *v, ExReadingLinkFn fn, void *user);
void ex_readingview_set_viewport(ExReadingView *v, float x, float y, float w, float h);
void ex_readingview_column(const ExReadingView *v, float *x, float *w);   /* left offset and width for a header whose text lines up with the page (after a layout; w is 0 before) */
void ex_readingview_set_head(ExReadingView *v, float px);   /* room above the first block for a header widget that scrolls with the page */
void ex_readingview_scroll(ExReadingView *v, float dy);
void ex_readingview_scroll_smooth(ExReadingView *v, float dy);   /* the wheel: eases over a few frames */
void ex_readingview_set_options(ExReadingView *v, int strict_line_breaks, int readable_line_length);   /* the settings of the same names */
void ex_readingview_set_properties(ExReadingView *v, int mode);   /* the setting properties_in_document: 0 visible, 1 hidden (the default), 2 source */
void ex_readingview_set_inline(ExReadingView *v);      /* a block of an editor's live preview: no margin, no column */
float ex_readingview_measure(ExReadingView *v, ExRenderer *r, float width, float base_size);   /* lays out for the width, returns the height */
void ex_readingview_set_page_scale(ExReadingView *v, float f);
void ex_readingview_set_vcenter(ExReadingView *v, int on);   /* a page shorter than the window stands in its middle, top to bottom (the slides, ISSUES 71) */   /* the readable width of the page grows with the text (slides); the text size itself comes with draw's base_size */
float ex_readingview_scroll_y(const ExReadingView *v);
void ex_readingview_set_scroll(ExReadingView *v, float y);
void ex_readingview_set_table_foot(ExReadingView *v, float em);   /* room under every table, in em (the editor's Add row strip) */
void ex_readingview_restore_scroll(ExReadingView *v, float y);
void ex_readingview_scroll_to_heading(ExReadingView *v, const char *name);   /* after the next layout, the heading whose text is `name` (ASCII case ignored) is at the top (ISSUES 119 i) */   /* go to y after the first layout that has room to scroll (a restored session) */
/* Lays out (if needed) for the viewport width and draws. */
void ex_readingview_draw(ExReadingView *v, ExRenderer *r, const ExTheme *t, float base_size);
/* Mouse: returns 1 if the press is on something clickable (it is then captured until the release, which follows the link or toggles the callout). */
int ex_readingview_mouse(ExReadingView *v, ExMouse kind, float x, float y);
/* The internal link under a window position (its target as in the note: Note#Heading), or 0. */
int ex_readingview_internal_link_at(ExReadingView *v, float x, float y, char *target, size_t cap);
void ex_readingview_key(ExReadingView *v, ExKey key);
char *ex_readingview_plain_text(const ExReadingView *v);
float ex_readingview_content_height(const ExReadingView *v);
/* 1 while equations are still to be laid out (a layout makes at most 24 new ones, so a frame's cost does not grow with the number of equations); for tests. */
int ex_readingview_math_pending(const ExReadingView *v);
/* 1 while Mermaid diagrams are still to be laid out (a layout makes at most 3 new ones); for tests. */
int ex_readingview_diagram_pending(const ExReadingView *v);
/* The cells of the tables of the last layout (a block of an editor's live preview holds one table), for the editor that edits a drawn table (W5): row 0 is the
 * header row, then the body rows (the delimiter row is not drawn); the rectangle is in the view's content coordinates, so on screen it is at (viewport x + x,
 * viewport y + y - scroll). Empty until the view has been laid out. */
size_t ex_readingview_cell_count(const ExReadingView *v);

/* Find in the page (W9). `f` (compiled by the find bar, which owns it) is searched in the text of the page as drawn; every match is drawn behind its text and the
 * current one in the selection color. A new pattern goes to the first match at or below the top of the page. NULL ends the find (the view then keeps nothing). The
 * matches exist once the page has been laid out (the next draw, or at once when it already was). At most 10,000 matches are kept. */
struct ExFind;
void ex_readingview_set_find(ExReadingView *v, struct ExFind *f);
size_t ex_readingview_find_count(const ExReadingView *v);
size_t ex_readingview_find_current(const ExReadingView *v);        /* 1 to the count, or 0 when no match is current */
int ex_readingview_find_failed(const ExReadingView *v);            /* 1 when the pattern took too long to match */
unsigned long ex_readingview_find_generation(const ExReadingView *v);   /* grows whenever the matches or the current one change: the find bar looks at it each frame */
int ex_readingview_find_step(ExReadingView *v, int dir);          /* next (dir >= 0) or previous match, wrapping; scrolls only if it is not on screen; 1 if there is one */
const char *ex_readingview_find_text(const ExReadingView *v, size_t *len);   /* the text searched (for tests) */
int ex_readingview_find_match(const ExReadingView *v, size_t i, size_t *start, size_t *end);
int ex_readingview_text_point(const ExReadingView *v, ExRenderer *r, const char *text, int nth, float *x, float *y);   /* QA: where drawn text shows */
int ex_readingview_find_rect(const ExReadingView *v, ExRenderer *r, size_t i, float *x, float *y, float *w, float *h);   /* where match i is drawn (its first band), for tests */

/* What the reader toggled in the callouts, as the session writes it (`c` or `o` and 16 hexadecimal digits for each, separated by spaces; malloc'ed, "" for none). The
 * state survives a new text (an edit) and is what a tab keeps (docs/formats.md, View state that stays). */
char *ex_readingview_callout_state(const ExReadingView *v);
void ex_readingview_set_callout_state(ExReadingView *v, const char *state);
int ex_readingview_cell(const ExReadingView *v, size_t i, int *row, int *col, float *x, float *y, float *w, float *h);

#endif
