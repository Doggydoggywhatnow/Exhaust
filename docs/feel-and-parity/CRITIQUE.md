# Critique

**How each point was checked.** *(run)*: I saw it in the real program, built in Release mode on Linux, with scripted input or with real pointer and key events on an X11 server. *(code)*: read in the source, not run. Line numbers are from `645901f`.

**Not checked:** Windows, macOS, Wayland, a real graphics card, a screen reader, input methods, pop-out windows, and the full `ctest` suite on my machine. CI was green for this commit on all 13 jobs. All 38 QA scenarios passed here.

## 1. What is good and must stay

- **Speed.** With 5,000 notes the first frame was drawn within about 55 ms and memory peaked at 36 MB *(run; no graphics card, 6 seconds after start)*. The binary is 17.8 MB. Obsidian cannot match this.
- **Typed text is safe by design:** a journal, atomic writes, conflict handling, file recovery.
- **Breadth:** graph, canvas, Bases, 22 kinds of Mermaid diagram, math, PDF export, plugins, spelling, a link-safe rename.
- **Tests:** about 190 tests, sanitizers, fuzzing, and scenarios that drive the real program.
- **Its own character:** a legible font, a quiet palette, a real accessibility tree.

## 2. Functioning: where it betrays the hand

Ordered by how often a person meets it.

| # | What happens | Cause |
| --- | --- | --- |
| F1 | **Double click, then one pixel of movement: the word is no longer selected.** The same for a triple click and Shift+click. Dragging after a double click selects letters, not words. *(run)* | `src/ui/editor.c:3893` stores the point pressed as the anchor, and `:3924` uses it on any motion, whatever was selected |
| F2 | **After a click on the ribbon's mode button, typing is lost.** The text never reached the file, and the space in it pressed the button again. *(run)* | `src/ui/ui.c:1146` moves keyboard focus to any button clicked, or to nothing |
| F3 | **On X11, a paste can insert the previous rich paste.** Copy a link, paste it, copy plain text elsewhere, paste: the link comes again. *(run, both builds)* | Exhaust asks for `text/html` first; SDL's `SDL_x11clipboard.c:200-220` never clears its transfer property, so a refused request returns the old content |
| F4 | **On Windows, links and formatting copied from a browser cannot arrive**, only plain text and bitmaps. *(code)* | `SDL_windowsclipboard.c:284-333` reads only text and BMP from other programs |
| F5 | **Holding a drag below the window scrolls one line and stops** until the mouse moves again. *(run)* | Scrolling happens only on events, never on a timer |
| F6 | **A click in the explorer opens nothing.** Files and folder names need a double click; search results too. *(run)* | `src/ui/ui.c:535-536`, `src/ui/list.c:232` |
| F7 | **Middle click and the Back and Forward buttons act as a left click.** A middle click on a tab does not close it. *(run)* | Every button that is not the right one is treated as the left: `src/main.c:5624-5660`, `src/ui/panes.c:160` |
| F8 | **Switching from live preview to reading mode jumps to the top** of a long note. *(run)* | The two views have separate scroll positions |
| F9 | **The tops of letters are cut off in a level 1 heading that wraps.** [Picture](shots/01-wrapped-heading-cut.png). *(run)* | `src/ui/editor.c:4217-4220` clips each wrapped row to one body-text row, and heading letters are taller |
| F10 | **A canvas larger than its pane opens with blank cards.** [Picture](shots/02-canvas-text-hidden.png). *(run)* | `zoom_hide_threshold` defaults to 100, so any zoom below 100% hides all text |
| F11 | **62 commands do nothing.** Ctrl+T, Ctrl+Shift+T, Ctrl+S, F1, split, pin, light/dark, new folder, copy path and more. *(run: each one was called)* | Declared in `docs/formats.md`, never bound |
| F12 | **Double click does not select a word in reading mode.** *(code)* | The reading view never looks at the click count |

F1 very likely explains part of [issue 8](https://github.com/Doggydoggywhatnow/exhaust/issues/8), and F3 may explain part of [issue 10](https://github.com/Doggydoggywhatnow/exhaust/issues/10). I did not prove either is the exact case reported.

**Why tests did not catch these.** The scenarios press and release at one point, with only the left and right buttons, no movement in between, and a clipboard that lives inside the program. They prove that a feature works, not that it survives a hand.

## 3. The page: live preview and reading mode

[The same note in both modes](shots/04-live-and-reading.png). *(run)*

- **They disagree about almost everything:** heading size, space around paragraphs, list spacing, callouts (one block or two, wider than the text or not), code blocks, table position. Pressing Ctrl+E moves the whole page.
- **Live preview is built on equal rows.** `line_height_px` (`editor.c:318`) is one height for everything; `line_air` (`:1135`) can only add whole blank rows, and a drawn table or picture is rounded up to whole rows. That is why there are gaps under tables and why headings sit oddly. **This is the main structural reason the page does not feel like Obsidian's**, and no amount of tuning fixes it.
- **Letters are placed on whole pixels** (`src/render/render.c:638-705`), so spacing between letters is slightly uneven at normal text sizes.
- **Smaller things:** checkboxes are sharp purple squares and a finished one has no tick; callouts have no icon; a link to a note that does not exist looks like any other link; tables are cramped.

## 4. The shell

*(run; compared with `screenshots/`)*

- **Purple frames everywhere.** A click on the explorer, canvas or a menu draws an accent outline around it, and the open note has a purple bar along its left edge. An outline like that should appear only when the keyboard moves the focus.
- **Nothing answers the pointer.** Rows in the explorer have no hover, popups have no shadow, the palette does not dim what is behind it, and nothing fades or slides.
- **The explorer does not show where you are.** The open note is not highlighted, there are no guide lines for nested folders, and `.canvas` and `.base` are plain text instead of a badge.
- **Icons sit in boxes**, two rows of them on the left and one on the right, so buttons are the loudest thing on screen.
- **The status bar always shows a developer hint** ("Typing, selecting, several cursors…"), and says "Live preview" on a canvas.
- **The [command palette](shots/05-palette.png)** lists dead commands among live ones, and its typed text is off-centre and jumps right when typing starts.
- **Settings are a tab squeezed between the sidebars**, with "Not in this version" drawn as a button many times over.
- **Backlinks show raw Markdown** (`[[To Do]]`, `**bold**`).
- **Canvas cards show raw Markdown** too, apart from headings.
- **[The graph](shots/03-graph-zoomed.png)** has rough edges at low zoom, and names overlap nodes.
- **[At 200% zoom](shots/06-window-200-percent.png)** the sidebars keep their share, and the note gets less than a quarter of a 1600-pixel window.

## 5. Features

The breadth is close; many things are one step short. `PARITYPLAN1.md` and `gaps3.md` already list most of it well, and I agree with their content. Two corrections:

- **The target has moved.** Those lists were made from Obsidian's help pages. Versions 1.13 to 1.16 added things that no Exhaust document plans: renaming a tag in every note, stepping through a note's pictures full screen, selecting a picture in the note with the keyboard, inverting pictures in dark mode, a menu inside the palette and switcher, merging several selected notes, and deleting a table by command. I searched the documents and the source for these; I did not try each one.
- **A feature counts only when it can be reached.** "Copy path" exists as code but its command is dead, and reading that as "built" hides the gap.

## 6. The code

Overall better than most projects of this size: clear module boundaries, careful comments, honest notes about limits. The problems are where change is most frequent:

- **`src/main.c` does too much:** 5,794 lines, about 485 functions, one `App` struct, and a `main()` of about 550 lines. It holds the event loop, tabs, export, import, paste, session and the test script engine.
- **Input has no type for the mouse button**, which is why F7 exists.
- **Widgets are handled by chains of type checks** in `main.c`, `ui.c` and the wheel handler. A new view must be added in several places, and forgetting one is a known kind of bug (`AGENTS.md` warns about it).
- **The layout rules exist twice**, once in `editor.c` and once in `reading_view.c`.
- **Themes cannot change much:** 37 colours but only 7 sizes, and none for tree rows, headings, icons, shadows or motion.
- **A Linux build can silently lose abilities.** If the X11 or Wayland headers are missing, SDL is built without them and nothing warns. That happened to my first build. `AGENTS.md`'s AppImage recipe does not mention the packages.
- **Three test databases are tracked in git** and change when tests run.

## 7. How the project works

- **The documents have outgrown their use:** about 245,000 words in `AGENTS.md`, `README.md` and `docs/`. Several plans overlap (`NEXT`, `PARITYPLAN1`, `gaps3`, `GAPS`, `GUI`), and none says which one is current for a given item.
- **Work has followed lists of issues, not use.** The last weeks fixed dozens of real but rare issues, while double click and focus stayed broken.
- **The owner has had too few builds to try.** Feel can only be judged by hand, so each phase of the plan ends with one.
