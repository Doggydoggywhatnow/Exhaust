# Plan

What I would do, in order. The reasons are in [`CRITIQUE.md`](CRITIQUE.md) (F1 to F12 are its numbers). The decisions this plan assumes are in [`README.md`](README.md).

## How to work through it

- One step at a time, top to bottom. Every step is its own commit or small set of commits, with CI green on all three systems before the next.
- Every step starts with a test that fails on today's program.
- `AGENTS.md` still holds: C only, no lost text, no change to notes the user did not make, 16 ms budgets, theme tokens instead of fixed values, `docs/formats.md` before a new name.
- Steps that change the look start with **one picture sent to the owner** before code.
- Each phase ends with a build the owner tries, using [the side-by-side test](#the-side-by-side-test). The next phase waits for the answer.
- Sizes: **S** is a small, contained change; **M** touches several files; **L** should be split into several commits.

---

## Phase 1. Hands

*The goal: nothing a person does with a mouse, a keyboard or a clipboard surprises them.*

### 1.1 Tests that click like a person (M, first)

- **Do.** In `src/ui/qa.c`, `tools/qa_run.c` and the script engine in `src/main.c`, add: a press, movement and release as separate steps; `jitter` (move 1 to 3 px while the button is held); `hold MS`; double and triple click with movement; Shift+click; middle, Back and Forward buttons.
- **Do.** Add a job on Linux CI that runs the program on a real X11 server (Xvfb, a small window manager, XTEST input) with a **separate program** that owns the clipboard and offers what a browser offers.
- **Done when** scenarios for F1, F2, F3, F5 and F7 exist and fail on today's program. Each is committed together with its fix, so CI stays green.

### 1.2 Selection (S) · F1, F12

- **Do.** In `ex_editor_mouse` (`src/ui/editor.c:3790-3975`), replace `drag_anchor` with the unit of the press (letter, word or line) and the range it selected. A drag selects from that range to the unit under the pointer. Shift+click keeps the old anchor, and dragging goes on from it. A press ignores movement under 3 px (scaled) until it really is a drag.
- **Do.** Put this in one small file, `src/ui/textselect.c`, and use it in the editor, the table cell editor (`editor.c:2011`), plain text boxes and the reading view, which gains double and triple click.
- **Test.** A unit test over all units, directions and movement, plus the scenarios of 1.1.

### 1.3 Keyboard focus (M) · F2

- **Do.** In `ex_ui_mouse` (`src/ui/ui.c:1146`), a press on a button or on an empty part of the shell leaves the focus where it is. Only text, lists, the tree, the graph, the canvas and tables take it.
- **Do.** Add `focus_active_view()` in `main.c`, called after a tab is opened, closed or activated, after a mode switch, and when a popup or dialog closes.
- **Do.** Remember whether the focus moved by keyboard. Draw the outline (`ui.c:889`) and the purple page bar only then.
- **Test.** For every button of the ribbon, tab strip and pane header: click it, then type. The text is in the note, except where the button opened a text box of its own.

### 1.4 Clipboard (M) · F3, F4

- **Do.** Patch the vendored SDL (`SDL_x11clipboard.c`): clear the transfer property before each request, treat a refusal as "nothing", and clear it after reading. Record the patch in `third_party/VERSIONS.md` and report it to SDL if the owner agrees.
- **Do.** In `src/platform/`, read the list of offered types once per paste, and decide from it.
- **Do.** On Windows, read the system's *HTML Format* and *PNG* clipboard types directly, since SDL does not.
- **Do.** Accept HTML in UTF-16 as well as UTF-8.
- **Test.** The X11 job: a link, then plain text, then a picture, then a link; each paste gives exactly the last copy. A Windows test sets and reads *HTML Format* in CI.
- **Then** ask the owner to repeat [issue 10](https://github.com/Doggydoggywhatnow/exhaust/issues/10).

### 1.5 One click, and every mouse button (M) · F6, F7

- **Do.** Add an `ExMouseButton` value to `ex_ui_mouse` and the widgets' mouse hooks. Fill it in one place in `main.c`. This is a wide but mechanical change (about 125 calls, mostly in tests).
- **Do.** One click opens a file, folds a folder, and opens a search result, backlink or bookmark. A press that turns into a drag opens nothing. Renaming stays on F2 and the menu.
- **Do.** Ctrl+click and middle click open in a new tab, for files and links. Middle click on a tab closes it. Back and Forward move through the pane's history.
- **Do.** On Linux, middle click in text pastes the primary selection, and selecting text sets it.
- **Test.** Scenarios for each. Scenarios 05 and 12 describe the double click; they change with the behaviour, and the commit says so.

### 1.6 Dragging past the edge (S) · F5

- **Do.** While a drag is held near or past an edge, ask for frames and scroll by elapsed time, faster the further out. One helper, used by the editor, reading view, explorer, lists and tables.
- **Test.** Hold still below the window for 1.5 seconds: the selection grows by many lines.

### 1.7 A mode switch keeps the place (S) · F8

- **Do.** Give the editor and the reading view the same pair of functions: "which source line is at the top, and how far into it" and "show this line there". Use them in `cmd_toggle_reading` (`main.c:2729`) and in the pane header button. Keep the caret too.
- **Test.** Scroll to line 60 of a long note, switch twice: the same line is at the top each time.

### 1.8 Four visible faults (S) · F9, F10

- Wrapped headings: clip the row to the height of its own letters (`editor.c:4217-4220`). Phase 2 removes the need.
- Canvas: hide the text of cards when its letters would be under 5 px, not at a zoom percentage. A `zoom_hide_threshold` the user has written is still respected. Change the default in `formats.md` first.
- Status bar: remove the hint (`main.c:5505`). Show the mode, word count and backlinks for notes only.
- Palette and switcher: centre the typed text, stop the jump to the right, and add a placeholder.

### 1.9 No dead commands (M) · F11

- **Do.** Carry out P1 of [`PARITYPLAN1.md`](../PARITYPLAN1.md), which already names the function to call for each command: P1a (tabs and windows), P1b (files), P1c (editor and application). 62 are left.
- **Do.** The palette shows only commands that can run now. A command with no function is not listed at all.
- **Test.** `commands_bound`: a command is bound, or on a short list with a reason. Run the ten most used shortcuts in the real program.

### 1.10 A build that cannot lose abilities (S)

- **Do.** On Linux, CMake stops with a clear message if SDL was configured without Wayland, X11, XFixes, XInput2, Xcursor or XRandR, unless an option allows it. Put the package list in one script used by CI and `AGENTS.md`.
- **Do.** CI builds the AppImage for the owner's tests from every push to `dev`. This is a test build, not the installer of slice 9.

**End of phase 1: build A goes to the owner.**

---

## Phase 2. Page

*The goal: the page is calm and well spaced, and switching modes changes the text, not the layout.*

### 2.1 One owner for positions (M, nothing visible changes)

- **Do.** In `src/ui/editor.c`, put every conversion between lines and screen positions behind four functions: the top of a line, the box of a row, the line at a height, and the total height. Today's equal rows stay underneath. Move all users to them: scrolling, caret, mouse, drawn blocks, folds, the table editor, find.
- **Test.** Existing editor tests and `frame_budget` are unchanged and green. A picture comparison shows no difference.

### 2.2 Real heights (L)

- **Do.** Store each line's height in pixels. Keep the sums in chunks of 512 lines, so Enter in a 100,000-line note updates one chunk. Hidden lines have height 0; lines not measured yet use an estimate.
- **Do.** When a line above the window turns out taller or shorter than estimated, move the scroll by the difference, so the text on screen stands still.
- **Do.** Remove `line_air` and the whole-row rounding of tables, pictures, equations and diagrams.
- **Test.** Fast scrolling through a big note never moves the top line backwards. `editor_cost` and `frame_budget` keep their limits.

### 2.3 One page style (M)

- **Do.** Add `src/ui/pagestyle.c`: for each kind of block, its text size, line height, space above and below, indent, padding, corner radius and colours, computed from the theme and settings. `editor.c` and `reading_view.c` both read it and keep no sizes of their own.
- **Do.** Start from live preview's present heading sizes, and make the gap between blocks in reading mode equal to one blank line in live preview.
- **Do.** Same left edge, same column width, same scrollbar room in both modes.
- **Test.** `modes_agree`: in a note with single blank lines, every block starts within 2 px of the same height in both modes. (Several blank lines in a row are drawn in live preview and collapse in reading mode, as Markdown requires.)

### 2.4 One way to draw each block (M) · GUI.md 15 to 18

- **Do.** Add `src/ui/blockdraw.c`, used by both modes: callouts with an icon, rounded corners and the width of the text; code blocks with the language and a copy button on hover; rounded checkboxes with a tick; quotes, lists and rules; roomier tables.
- **Do.** Links to missing notes are dimmer; web links have a small mark; links to notes are underlined only on hover. The high-contrast theme keeps underlines.
- **Test.** The scenarios of both modes, plus a picture of each block in both themes.

### 2.5 Sharper text (M) · GUI.md 19

- **Do.** In `src/render/render.c:638-705`, place letters at quarter pixels sideways and keep whole pixels vertically. Use unrounded advances for measuring as well. Watch the size of the glyph atlas.
- **Do.** Turn off the slashed zero in prose if the font allows it, and keep it in code.
- **Test.** The same word drawn at four offsets has the same spacing. Memory on the 5,000-note vault stays under 60 MB (36 MB now).

**End of phase 2: build B goes to the owner.**

---

## Phase 3. Shell

*The goal: the notes are the loudest thing on screen. Own icons, own colours, the README's notebook style; the reference screenshots give the arrangement only.*

### 3.1 The vocabulary (M)

- **Do.** Add theme tokens for: tree and list row height, tab and status text size, heading sizes, icon size, control padding, popup shadow, backdrop, hover colour, and two durations (about 80 ms and 150 ms). Add a *Reduce motion* setting, following the system's where it can be read.
- **Do.** Add one shadow function and one "ease this value over time" helper. They ask for frames only while something moves.
- **Test.** `no_color_literals` gains sizes. An idle program draws no frames.

### 3.2 Tabs, ribbon and pane header (M) · GUI.md 3, 4, 7 to 10

- **Do.** Flat icons without boxes. Tabs share the width equally down to a minimum, with the close button on hover. The open tab joins the page below it.
- **Do.** Ribbon: actions only. Sidebar switches move to the ends of the tab strip.
- **Do.** Pane header: centred path of folders, each clickable; back and forward on the left; mode and menu on the right.
- Then tab behaviour, from P2 of `PARITYPLAN1.md`: pinning, stacking, reopening, the tab menu.

### 3.3 Explorer (M) · GUI.md 5, 11 to 14

- **Do.** Highlight the open note and reveal it when it changes (with a setting). Hover colour, guide lines for folders, denser rows, a badge for files that are not notes, a muted extension.
- **Do.** The toolbar becomes one centred row of flat icons. The vault switcher, help and settings sit at the bottom.

### 3.4 Popups (M) · GUI.md 35, 36

- **Do.** One popup look for menus, palette, switcher, suggestions and dialogs: shadow, rounded corners, a quiet highlight, a dimmed background for palette and dialogs. No outline on the first item.
- **Do.** Context menus grouped the same way everywhere, with icons and shortcuts. *Cut* and *Copy* are shown greyed, so entries do not move about.
- **Do.** The switcher ranks matches at word starts higher, ignores accents, and lists recent notes, then all notes.

### 3.5 Settings (M) · GUI.md 29 to 34

- **Do.** A panel over the window, closed by Esc or a click outside. Rows are flat: name and explanation on the left, control on the right.
- **Do.** Things that are not in this version leave the pages and move to one list at the end of *General*, with a line saying what is planned. Update the README and `stubs_disabled` to match.
- **Do.** Every page has an icon. Arrow keys move, Ctrl+F searches.

### 3.6 Right sidebar and status bar (S) · GUI.md 2, 23 to 26

- **Do.** Backlinks and search results show formatted text with the match highlighted, not raw Markdown. *Unlinked mentions* becomes a second section that folds.
- **Do.** The status bar is a small group at the bottom right.

### 3.7 Graph, canvas and the empty tab (M) · GUI.md 27, 28

- **Do.** Graph: smooth edges at every zoom, names that fade in with zoom and avoid each other, and a view that fits its pane on opening.
- **Do.** Canvas: cards draw through the reading view of phase 2, so Markdown, checkboxes, links and pictures look the same as on a page. Keep each card's drawing until it changes. The purple frame goes with 1.3.
- **Do.** The empty tab offers *New note*, *Open a note*, *Today's note* and recent notes ([issue 5](https://github.com/Doggydoggywhatnow/exhaust/issues/5)).

### 3.8 The window (L) · GUI.md 6

- **Do.** Below a set width the sidebars give way first, so the note always keeps room, including at 200% zoom.
- **Do.** [Issue 2](https://github.com/Doggydoggywhatnow/exhaust/issues/2) (narrow wrapping, then a small handle) after the owner has seen a picture, as the issue asks. [Issue 1](https://github.com/Doggydoggywhatnow/exhaust/issues/1) (stacking by dragging to the top or bottom).
- **Do.** Last, and with a switch: the tab strip as the title bar, with the system's own buttons where the system allows it.

**End of phase 3: build C goes to the owner.**

---

## Phase 4. Features

`PARITYPLAN1.md` has the steps for each P item; this table sets the order and adds what is newer than that plan. Start with its P0 (try every row in the real program), because my own check of the last group below was by reading only.

| Order | What | Where the steps are |
| --- | --- | --- |
| 4.1 | Writing: `[[##` and `[[^^`, highlight colours, the remaining editor items | P3, P4, P8 |
| 4.2 | Properties: types, icons, editing in reading mode, date display settings | P6 |
| 4.3 | Embeds: notes, headings, blocks, pictures and audio inside the page | P12 |
| 4.4 | Bases: toolbar for sort, filter, group and properties; editing cells; collapsible groups; reordering filters | P9 |
| 4.5 | Canvas: alignment, export as an image, the rest of its menu | P11 |
| 4.6 | Living in a synced folder, tested against real sync conflicts | P7 |
| 4.7 | PDF viewer: text selection, links to a quote, outline, search | P10 |
| 4.8 | Plugins: panes that are saved, more of the API, settings pages | P13 |
| 4.9 | Startup report and debug information | P5 |
| 4.10 | New in Obsidian 1.13 to 1.16 and in no Exhaust plan | below |

**4.10 in detail** (each S or M):

1. *Pictures in the note:* select one with the arrow keys, Backspace removes it, `+` and `-` resize it, a click shows it large and steps through the note's pictures. `![[x.png#invert]]` inverts it in a dark theme.
2. *Tags pane:* rename a tag, or drag it under another, in every note at once. It uses the link-safe rename's confirmation and undo.
3. *A default template for new notes*, applied to every blank note except daily and unique notes.
4. *Format keys with nothing selected* do not leave `****` behind; the next text typed gets the format.
5. *Menus inside the switcher and palette:* the right arrow opens the actions of the highlighted note or command.
6. *Merge several selected notes*, *Copy link* on links, and *Delete table* as a command.
7. *Lists:* moving or indenting an item takes its nested items along.

**Left out**, as the README decides: hosted sync and publishing, a web viewer, PDF annotation, Obsidian's JavaScript plugins. The last is the largest real gap for someone who depends on a community plugin, and the release notes should say so plainly.

**End of phase 4: build D goes to the owner.**

---

## Phase 5. Release

As decided in [`NEXT.md`](../NEXT.md): T5 (measurements as a gate on three systems), then I1 to I5 (installers), then R4 and R5. Two additions:

- Slice 9 does not start until the owner has used build D for real notes for a week.
- Windows and macOS get a hand test of their own before the installers. Nobody has yet used Exhaust by hand there, as far as the documents say.

---

## Code clean-up, done along the way

Each item goes with the phase that already opens those files. Moves are separate commits with no change in behaviour.

| With | What |
| --- | --- |
| Phase 1 | Split `src/main.c`: event loop and input, script engine (left out of release packages), paste and drop, commands, tabs and session, export and import. `main.c` ends under 1,000 lines. Divide `App` into one struct for each. |
| Phase 2 | Layout rules exist once (`pagestyle.c`, `blockdraw.c`). Split `editor.c` into input, layout and drawing. |
| Phase 3 | Each widget type gets a table of functions (draw, mouse, key, text, wheel, accessibility), replacing the chains of type checks. A new view is then added in one place. |
| Any time | Stop tracking the test databases (`panels_test_index/`, `rename_test_db_all/`) and write them to a temporary folder. |
| Any time | Documents: one short status file that says which plan is current. `AGENTS.md` keeps its rules and loses its history, which moves to `docs/history.md`. |

---

## The side-by-side test

The owner, or anyone, does each of these in both programs with the same vault. **Parity means nobody can say which program did it worse.**

1. Double-click a word, drag to select more words, copy.
2. Triple-click a paragraph and replace it by typing.
3. Hold a selection past the bottom of the window until it reaches the end.
4. Copy a link in the browser and paste it. Copy plain text and paste that.
5. Click a ribbon button, then go on typing.
6. Click ten notes in the explorer quickly.
7. Middle-click a link, then middle-click its tab.
8. Go back and forward with the mouse buttons.
9. Scroll to the middle of a long note and press Ctrl+E twice.
10. Write a list with nested tasks, tick some, move one up.
11. Type `[[`, choose a note, then a heading in it.
12. Edit three cells of a table and add a row.
13. Paste a screenshot and resize it.
14. Open the palette and run a command from memory.
15. Open a note with the switcher by part of its name.
16. Rename a note that others link to, then follow one of those links.
17. Drag a tab to split the window, then close the split.
18. Close a tab by mistake and bring it back.
19. Search for a phrase and jump to the third result.
20. Change the theme, text size and one shortcut in settings.
21. Move around a canvas with ten cards and edit one.
22. Zoom the graph from everything to one note.
23. Make the window narrow, then wide again.
24. Do steps 1 to 10 at 150% and 200% zoom.
25. Close the program in the middle of a sentence and open it again.

**Measured in CI as well:** no dead command, `modes_agree`, no lost text, a key press on screen in the next frame, no frames while idle, and the size, start and memory limits that exist today.

## What this plan does not know

- Nothing here was seen on Windows, macOS or Wayland. The Windows clipboard step comes from reading SDL's source.
- Step 2.2 is the riskiest: folds, drawn tables, pictures and several cursors all depend on the rows it replaces. That is why 2.1 comes first and changes nothing visible.
- Whether F1 and F3 are all of [issue 8](https://github.com/Doggydoggywhatnow/exhaust/issues/8) and [issue 10](https://github.com/Doggydoggywhatnow/exhaust/issues/10): two of the three points in issue 8 were not reproduced.
