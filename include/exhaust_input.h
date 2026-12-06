/* Text input (including input method editors, IME) on top of SDL3's text input
 * events. Windowing code feeds SDL events to ex_text_event_decode(); everything
 * after that is plain data. IME and the clipboard need a real display and
 * keyboard, so they are on the maintainer checklist rather than in CI. */
#ifndef EXHAUST_INPUT_H
#define EXHAUST_INPUT_H

#include <stddef.h>
#include "exhaust_editor.h"

#ifdef __cplusplus
extern "C" {
#endif

struct SDL_Window;
union SDL_Event;

typedef enum ExTextEventKind {
    EX_TEXT_NONE = 0,
    EX_TEXT_COMMIT,    /* text to insert at the cursor */
    EX_TEXT_COMPOSING  /* IME composition in progress; empty text means it was cancelled */
} ExTextEventKind;

typedef struct ExTextEvent {
    ExTextEventKind kind;
    char text[512];     /* UTF-8, NUL terminated, cut at a character boundary if too long */
    int cursor_start;   /* for COMPOSING: selected part inside the composition, in characters */
    int cursor_length;
} ExTextEvent;

/* Starts or stops text input for a window (shows or hides the on-screen keyboard
 * and enables IME). The area is the text cursor's rectangle in window
 * coordinates, so the IME can place its candidate list next to it. */
void ex_text_input_start(struct SDL_Window *window);
void ex_text_input_stop(struct SDL_Window *window);
void ex_text_input_set_area(struct SDL_Window *window, int x, int y, int w, int h);

/* The editing key for a letter shortcut. `keycode` is what the key produces on the user's layout (a lower case
 * ASCII letter on Latin layouts, so Ctrl+Z is the key labelled Z on QWERTZ and AZERTY); on layouts with other
 * letters (Cyrillic, Greek, ...) the key is found by its position (`scancode`, USB usage: A is 4 ... Z is 29), as
 * on a US keyboard. Returns 1 and sets *key for A, B, C, I, K, V, X, Y and Z, else 0. */
int ex_key_from_keycode(unsigned keycode, int scancode, ExKey *key);

/* Turns an SDL text input or text editing event into an ExTextEvent. Returns 1
 * if the event was one, else 0. */
int ex_text_event_decode(const union SDL_Event *event, ExTextEvent *out);

/* Maps an SDL key-down event to the editor's key and modifier bits (EX_MOD_PRIMARY
 * is Ctrl, or Cmd on macOS). Returns 1 if the key is one the editor knows. */
int ex_key_from_sdl(const union SDL_Event *event, ExKey *key, int *mods);
/* Maps SDL's modifier state to EX_MOD_* bits. */
int ex_mods_from_sdl(void);

/* Counts the presses of a double or triple click (ISSUES 127). A press is the next of a series only if it comes within 400 ms of the last, is of the same button in the same
 * window, and lands within `slop` pixels of the last press (the system's double-click distance, about 5 px on a screen of density 1): two quick clicks in different places are
 * two single clicks, not a double click that selects a word. `x` and `y` are in the same unit as `slop`. Start with a zeroed tracker. Returns 1 for the first press of a series. */
typedef struct ExClickTracker { unsigned long long time; float x, y; int count, button; unsigned window; } ExClickTracker;
int ex_click_next(ExClickTracker *t, unsigned long long now_ms, float x, float y, int button, unsigned window, float slop);

#ifdef __cplusplus
}
#endif
#endif
