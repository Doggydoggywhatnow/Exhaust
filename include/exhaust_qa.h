/* QA scripts: checks on the real program, written by name instead of by pixel position.
 *
 * The real program reads a script when EXHAUST_SCRIPT names a file (src/main.c). The old commands (wait, move, down, up, key, text, shot ...) send
 * input by window position; this module adds commands that find a widget by its accessible name and role, act on it the way a person would (a real
 * mouse click at its centre), and check what came of it: a widget shown, the focus, the text of the note, a file on disk, the open view, a colour
 * drawn. A failed check prints "QA FAIL" with the script's line, and the program exits with 1. tools/qa_run.c runs scenario files (the .qa files in tests/qa)
 * with a vault of their own; docs/QA.md is the manual.
 *
 * A target is "[role:]name": name matches the accessible name exactly, "~text" matches names that contain text (case ignored), and a role
 * (button, label, text-input, list, list-item, tree, tree-item, tab-list, tab, group, window) narrows it. "focus" alone is the focused widget.
 * A trailing "#N" picks the N-th match (from 1) in tree order. */
#ifndef EXHAUST_QA_H
#define EXHAUST_QA_H

#include <stddef.h>
#include <stdint.h>
#include "exhaust_ui.h"

#ifdef __cplusplus
extern "C" {
#endif

enum { EX_QA_MOUSE_MOVE, EX_QA_MOUSE_DOWN, EX_QA_MOUSE_UP, EX_QA_MOUSE_RDOWN, EX_QA_MOUSE_RUP, EX_QA_MOUSE_WHEEL };   /* WHEEL: clicks is the notches (below 0 down) */

/* What the module needs from the application. Every callback may be NULL (the commands that need it then fail with a message). */
typedef struct ExQaHost {
    void *user;
    ExUi *(*ui)(void *user);                                                   /* the interface and root widget of the window the script talks to */
    ExWidget *(*root)(void *user);
    ExWidget *(*overlay)(void *user);                                          /* the window's dialogs and popups, or NULL */
    void (*mouse)(void *user, int kind, float x, float y, int clicks);         /* push a mouse event, as a person's input */
    void (*text)(void *user, const char *utf8);                                /* push one text event */
    int (*command)(void *user, const char *id);                                /* run a command of the registry: 0, or <0 as ex_commands_run */
    void (*tab)(void *user, const char **view, const char **mode, const char **path);   /* the active tab, or NULLs */
    const char *(*vault)(void *user);                                          /* the vault's folder, or NULL */
    uint8_t *(*pixels)(void *user, int *w, int *h);                            /* a fresh frame of the window, RGB, malloc'ed */
    int (*color)(void *user, const char *token, uint8_t rgb[3]);               /* a colour token of the current theme: 1 if known */
    double (*max_frame_ms)(void *user, int reset);                             /* the slowest frame since the last reset */
    int (*text_point)(void *user, uint64_t widget, size_t offset, float *x, float *y);
    int (*text_named)(void *user, uint64_t widget, const char *text, int nth, float *x, float *y);   /* a reading view: the middle of the nth place its drawn text shows `text` (2026-12-10) */   /* where the text at a byte offset of an editor is drawn (its middle height): 1, or 0 */
    int (*item_point)(void *user, uint64_t widget, const char *name, float *x, float *y); /* the middle of a thing a view draws by name (a graph's node, a canvas's card): 1, or 0 */
} ExQaHost;

typedef struct ExQa ExQa;

enum { EX_QA_DONE = 0, EX_QA_AGAIN = 1, EX_QA_FAIL = 2, EX_QA_UNKNOWN = 3, EX_QA_QUIT = 4 };

ExQa *ex_qa_create(const ExQaHost *host);
void ex_qa_free(ExQa *q);

/* Runs one line of a script at time now_ms. EX_QA_AGAIN: call again with the same line later (a wait that has not come true yet; `next_ms` says when);
 * EX_QA_FAIL: the message is in ex_qa_error; EX_QA_UNKNOWN: not a QA command (the caller's own commands). line_no is for messages. */
int ex_qa_step(ExQa *q, const char *line, int line_no, uint64_t now_ms, uint64_t *next_ms);
const char *ex_qa_error(const ExQa *q);
int ex_qa_checks(const ExQa *q);                         /* the checks that passed */

/* The tree as text: one line per node with role, name, bounds, value (cut) and focus. malloc'ed. */
char *ex_qa_dump(ExQa *q);

/* Matching, for tests: 1 if the node's role and name fit the target (without "#N"). */
int ex_qa_target_matches(const char *target, int role, const char *name);

#ifdef __cplusplus
}
#endif
#endif
