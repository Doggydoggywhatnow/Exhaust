/* Reading mode, the model: a note as blocks of styled inline pieces, built with md4c plus Exhaust's
 * own handling of what md4c does not know (front matter, comments, callouts, wikilinks and embeds,
 * highlights, tags, footnotes, block IDs). The reading view draws it; the PDF export will too.
 * Nothing here changes the note. */
#ifndef EXHAUST_READING_H
#define EXHAUST_READING_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

enum { EX_RS_BOLD = 1, EX_RS_ITALIC = 2, EX_RS_STRIKE = 4, EX_RS_HIGHLIGHT = 8, EX_RS_CODE = 16, EX_RS_SUB = 32, EX_RS_SUP = 64, EX_RS_UNDERLINE = 128 };

typedef enum ExRSpanKind {
    EX_RSK_TEXT,
    EX_RSK_LINK_EXTERNAL,    /* target is a URL */
    EX_RSK_LINK_INTERNAL,    /* target is a note name, optionally with #Heading or #^block */
    EX_RSK_TAG,              /* target is the tag without the # */
    EX_RSK_FOOTNOTE_REF,     /* text is the number, target the footnote's name */
    EX_RSK_IMAGE,            /* a placeholder until images are drawn (6c); text is the alt text, target the source */
    EX_RSK_EMBED,            /* ![[target]]: a placeholder until embeds are drawn (6c) */
    EX_RSK_MATH,             /* text is the LaTeX source (drawn as source until 6d) */
    EX_RSK_BREAK,            /* a hard line break */
    EX_RSK_TASK              /* a click on a task box: target is the number of the box in the page (0, 1, 2 ... in text order), a colon and the state it was drawn in (1 open, 2 done, 3 other): "3:1" (GitHub issue 7) */
} ExRSpanKind;

typedef struct ExRSpan {
    ExRSpanKind kind;
    unsigned style;
    char *text;
    char *target;
} ExRSpan;

typedef enum ExRBlockKind {
    EX_RBK_PARAGRAPH, EX_RBK_HEADING, EX_RBK_CODE, EX_RBK_MATH, EX_RBK_HR, EX_RBK_TABLE_ROW, EX_RBK_CALLOUT_TITLE, EX_RBK_FOOTNOTES_TITLE
} ExRBlockKind;

typedef struct ExRCell { ExRSpan *spans; size_t n; int align; } ExRCell;   /* align: 0 none, 1 left, 2 center, 3 right */

#define EX_READ_MAX_FRAMES 8

typedef struct ExRBlock {
    ExRBlockKind kind;
    int level;                          /* heading level 1 to 6 */
    ExRSpan *spans; size_t nspans;      /* paragraph, heading, callout title */
    char *code; char *lang;             /* code block text and language; math block source */
    ExRCell *cells; size_t ncells; int header_row;   /* table row */
    /* the containers this block is in, outermost first: a quote has callout -1, a callout its type (0 to 12) */
    int nframes; int frame_callout[EX_READ_MAX_FRAMES]; int frame_id[EX_READ_MAX_FRAMES]; int frame_fold[EX_READ_MAX_FRAMES];
    int list_depth;
    char *marker;                       /* the bullet or number of a list item, on its first block */
    int task;                           /* 0 none, 1 open, 2 done, 3 other */
} ExRBlock;

/* What the reading view needs to draw embedded media (6c-v): see src/ui/reading_view.h. */
struct ExImageCache;
typedef struct ExReadingMedia {
    void *user;
    struct ExImageCache *images;                                           /* the pictures' textures (the view asks, never decodes) */
    int (*resolve)(void *user, const char *name, char *path, size_t cap);  /* a file of the vault by the name written in the note: 1 with its path */
    int (*audio_state)(void *user, const char *path);                      /* 0 not the one the player holds, 1 paused, 2 playing */
} ExReadingMedia;

/* Whether a name is an embeddable file by its extension: 1 image, 2 audio, 3 video, 4 PDF, 5 canvas, 0 not. */
int ex_embed_media_kind(const char *name);
/* Splits `name|size#fragment` as written in an embed: the file name (without the size and the fragment), the size part (`640x480` or `100`, or empty) and the
 * fragment (after the #, or empty). Each out buffer may be NULL. */
void ex_embed_split(const char *target, char *name, size_t ncap, char *size, size_t scap, char *frag, size_t fcap);

typedef struct ExReading ExReading;

/* Builds the reading model of a note's text (front matter, comments and footnote definitions removed from the flow). */
ExReading *ex_reading_build(const char *text, size_t len);
/* strict_line_breaks != 0: a single line break inside a paragraph is a blank (CommonMark); 0 shows it as a line break (the default of the setting). */
ExReading *ex_reading_build_ex(const char *text, size_t len, int strict_line_breaks);
/* The same with the setting properties_in_document (0 visible, 1 hidden, 2 source): visible makes the properties of the note's front matter the first block, a two-column
 * table (the one live preview draws); source makes them a code block; hidden leaves them out (what the other builders do). */
ExReading *ex_reading_build_props(const char *text, size_t len, int strict_line_breaks, int props);
/* The properties of a front matter (y: its text with the two `---` lines) as Markdown for a table of two columns with no header, one row for each first level key; a list's
 * items are joined by commas. malloc'ed; *nrows the rows it has (the reading builder leaves the table out when there are none). */
char *ex_props_table_markdown(const char *y, size_t n, size_t *out_len, size_t *nrows);
void ex_reading_free(ExReading *r);
size_t ex_reading_block_count(const ExReading *r);
const ExRBlock *ex_reading_block(const ExReading *r, size_t i);
/* The note as plain text, one block to a line (for screen readers, search and tests). malloc'ed. */
char *ex_reading_plain_text(const ExReading *r);
/* A readable dump of the model, one line per block, with the inline styles written as Markdown-like marks (the golden file of the tests). malloc'ed. */
char *ex_reading_dump(const ExReading *r);

#ifdef __cplusplus
}
#endif
#endif
