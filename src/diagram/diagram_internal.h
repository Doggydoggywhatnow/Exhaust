/* Shared by the diagram parsers and layouts (6d-ii, 6d-iii); not public. */
#ifndef EXHAUST_DIAGRAM_INTERNAL_H
#define EXHAUST_DIAGRAM_INTERNAL_H

#include <stddef.h>
#include <stdint.h>
#include "exhaust_diagram.h"

#define DG_MAX_INPUT 40000
#define DG_MAX_NODES 600
#define EXD_MAX_CUSTOM 160

struct ExDiagram {
    ExFont *font;
    ExDiagKind kind;
    ExDItem *items; size_t n, cap;
    float *pts; size_t npts, cappts;
    char *text; size_t ntext, captext;
    float w, h;
    char err[120];
    int has_err;
    uint32_t custom[EXD_MAX_CUSTOM]; int ncustom;   /* colors the text gives: role EXD_C_CUSTOM + i */
    struct DgLink { size_t item; char *target; int external; } *links; size_t nlinks;   /* ex_diagram_link: item is the box of the node */
    const char *cfg; size_t cfglen;   /* while parsing: the text before the type line (front matter, %%{init}%%), for dg_config */
    char *title;   /* the front matter's `title:` (or a type's own `title` line); drawn above the diagram unless the type drew it (titled) */
    int titled;
};

/* line-by-line reading of the source: blank lines and comment lines (%%) are skipped, the line is trimmed */
typedef struct DgLines { const char *s; size_t n, pos; } DgLines;
int dg_next_line(DgLines *L, const char **line, size_t *len);
int dg_indent(const DgLines *L, const char *line);   /* the indentation of a line dg_next_line returned (a tab counts 4) */

void dg_fail(ExDiagram *d, const char *fmt, ...);
ExDItem *dg_add(ExDiagram *d, int kind);                                    /* a zeroed item of this kind (NULL when out of memory), at the end */
uint32_t dg_add_points(ExDiagram *d, const float *xy, size_t npoints);      /* returns the first index in pts (in floats) */
uint32_t dg_add_string(ExDiagram *d, const char *s, size_t n);

/* shortcuts */
ExDItem *dg_box(ExDiagram *d, int kind, float x, float y, float w, float h, int fill, int stroke);
ExDItem *dg_line(ExDiagram *d, const float *xy, size_t npoints, int color, int dash, int head_start, int head_end);
ExDItem *dg_label(ExDiagram *d, float x, float y, const char *s, size_t n, int align, float size, int color, int bold);

/* text in em at font size 1: width of the widest line, height of all lines (1.25 per line) */
void dg_text_size(ExDiagram *d, const char *s, size_t n, float size, float *w, float *h);
float dg_line_height(void);
float dg_first_line_y(float cy, const char *s, float size);   /* the anchor of a label centred on cy: the middle of its first line */
/* a label cleaned for drawing: <br> becomes a line break, other tags go, #quot; #amp; #lt; #gt; are decoded, surrounding quotes go. malloc'ed. */
char *dg_clean_label(const char *s, size_t n);
char *dg_strndup(const char *s, size_t n);
/* the text with line breaks put at spaces so no line is wider than maxw em at this size (a longer word stays whole). malloc'ed. */
char *dg_wrap(ExDiagram *d, const char *s, float size, float maxw);
/* moves everything so the content starts at (pad, pad) and sets the size */
void dg_finalize(ExDiagram *d, float pad);
/* turns the items from `from` on: x becomes y (a left-to-right layout becomes top-to-bottom); flip: and bottom-to-top */
void dg_transpose(ExDiagram *d, size_t from, int flip);
/* a setting of the front matter or an init directive: `key: value` or `'key': 'value'` (the first found, any section), malloc'ed, or NULL */
char *dg_config(const ExDiagram *d, const char *key);
void dg_mirror_x(ExDiagram *d, size_t from);   /* x becomes -x (left and right alignment swap) */

/* ---- styles (2026-12-07): `style`, `classDef`, `class`, `:::`, `linkStyle` ---- */
enum { DGS_FILL = 1, DGS_STROKE = 2, DGS_COLOR = 4, DGS_WIDTH = 8, DGS_DASH = 16, DGS_BOLD = 32, DGS_ITALIC = 64 };
typedef struct DgStyle { unsigned has; uint32_t fill, stroke, color; float width; int dash, bold; } DgStyle;   /* width in px of Mermaid (16 px = 1 em) */
int dg_parse_color(const char *s, size_t n, uint32_t *rgba);           /* #rgb #rgba #rrggbb #rrggbbaa rgb() rgba() hsl() a CSS name, transparent, none; 1 if read */
void dg_style_parse(const char *s, size_t n, DgStyle *st);             /* `fill:#f9f,stroke:#333,stroke-width:4px,color:#fff,stroke-dasharray: 5 5`, merged into st */
void dg_style_merge(DgStyle *into, const DgStyle *from);
int dg_color_role(ExDiagram *d, uint32_t rgba);                        /* the role of a custom color (EXD_C_CUSTOM + n), or EXD_C_NONE for a transparent one */
/* the style of a shape and its text: the fill, the outline and its width and dashes, the text's color (the best of text and background on a custom fill
 * when the style names no color) and weight */
void dg_style_box(ExDiagram *d, ExDItem *box, ExDItem *text, const DgStyle *st);
void dg_style_line(ExDiagram *d, ExDItem *line, const DgStyle *st);
/* named classes (classDef) */
typedef struct DgClasses { char **name; DgStyle *st; int n; } DgClasses;
void dg_classdef(DgClasses *c, const char *s, size_t n);               /* the text after `classDef`: `name[,name] styles` */
const DgStyle *dg_class_get(const DgClasses *c, const char *name, size_t n);
void dg_classes_free(DgClasses *c);
/* the style of a thing with these classes (names separated by spaces or commas, NULL for none) and its own style: `default` first, then the classes,
 * then its own */
DgStyle dg_style_of(const DgClasses *c, const char *classes, const DgStyle *own);
/* adds the names of `s` (separated by commas or spaces) to the list *list (malloc'ed, separated by spaces) */
void dg_add_classes(char **list, const char *s, size_t n);

int dg_flowchart(ExDiagram *d, DgLines *L, const char *first_line, size_t first_len);
int dg_sequence(ExDiagram *d, DgLines *L);
int dg_class(ExDiagram *d, DgLines *L);
int dg_state(ExDiagram *d, DgLines *L, const char *first_line, size_t first_len);
int dg_er(ExDiagram *d, DgLines *L);
int dg_pie(ExDiagram *d, DgLines *L, const char *first_line, size_t first_len);
int dg_gantt(ExDiagram *d, DgLines *L);
int dg_mindmap(ExDiagram *d, DgLines *L);
int dg_timeline(ExDiagram *d, DgLines *L);
int dg_journey(ExDiagram *d, DgLines *L);
int dg_quadrant(ExDiagram *d, DgLines *L);
int dg_gitgraph(ExDiagram *d, DgLines *L, const char *first_line, size_t first_len);
int dg_xychart(ExDiagram *d, DgLines *L, const char *first_line, size_t first_len);
int dg_requirement(ExDiagram *d, DgLines *L);
int dg_sankey(ExDiagram *d, DgLines *L);
int dg_packet(ExDiagram *d, DgLines *L);
int dg_kanban(ExDiagram *d, DgLines *L);
int dg_treemap(ExDiagram *d, DgLines *L);
int dg_block(ExDiagram *d, DgLines *L);
int dg_radar(ExDiagram *d, DgLines *L);
int dg_c4(ExDiagram *d, DgLines *L);
int dg_architecture(ExDiagram *d, DgLines *L);

/* a layered graph layout shared by the flowchart, the class, the state and the entity-relationship diagrams */
typedef struct LgNode { float w, h; float x, y; } LgNode;    /* x, y: the centre after the layout */
typedef struct LgEdge { int a, b; float lw, lh; int minlen; float *pts; int npts; float lx, ly; } LgEdge;   /* pts: the route's points; lx, ly: where a label goes */
typedef struct LgGraph {
    LgNode *nodes; int nn;
    LgEdge *edges; int ne;
    int dir;               /* 0 TB, 1 BT, 2 LR, 3 RL */
    float nodesep, ranksep;
} LgGraph;
/* shared by the graph-like types (class, state, entity-relationship) */
void dg_clip_box(float cx, float cy, float w, float h, int shape, float tx, float ty, float *ox, float *oy);   /* shape: EXD_RECT (any box), EXD_ELLIPSE or EXD_DIAMOND */
void dg_add_link(ExDiagram *d, size_t item, const char *target, size_t n, int external);
float *dg_basis(const float *p, int np, int *nout);
ExDItem *dg_edge_line(ExDiagram *d, const LgGraph *g, int e, int shape_a, int shape_b, int color, int dash, int hs, int he);   /* a link as a line from node a to node b */
void dg_edge_label(ExDiagram *d, float cx, float cy, const char *s, float size);    /* a text on a background that hides the line under it */
void dg_append(ExDiagram *dst, const ExDiagram *src, float dx, float dy);           /* copies the items of another diagram, moved */
/* a flowchart shape that opens at *pos (`[text]`, `(text)`, `((text))`, `{text}`, `[/text/]` ...): 1 with the shape and its label (malloc'ed) and *pos
 * past it, 0 when none opens there, -1 (and an error) when it is not closed. Shared by the flowchart and block diagrams. */
int dg_shape_at(ExDiagram *d, const char *s, size_t n, size_t *pos, int *shape, char **label);
void dg_shape_size(ExDiagram *d, int shape, const char *label, float *w, float *h);   /* the size a node of this shape needs for its label */
/* parses `<number>` of a text; returns the end of the number or NULL */
const char *dg_parse_number(const char *s, double *v);

int lg_layout(LgGraph *g);           /* fills nodes[].x, y and edges[].pts (malloc'ed, freed by lg_free), lx, ly; returns 0 on success */
void lg_free(LgGraph *g);            /* frees the routes only */

#endif
