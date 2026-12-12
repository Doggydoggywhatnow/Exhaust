# Handoff 7 (2026-12-12)

This covers what was done after [`handoff6.md`](handoff6.md): commits `d1e2cf7` to `3c7119e` on `dev`, from 2026-12-07 to 2026-12-11. It also covers what is left and the traps found on the way. Every commit named here ended green on all 13 CI jobs:

- `3f99370` fixed the only red job of `67d91f7`: Windows, `a11y_wrapper`.
- `dc072a8` fixed the only red job of `78869c4`: the leak that `sanitizers` found.

None of this work has been tried by hand yet (section 6).

## 1. QA scenarios (2026-12-07, the owner asked for tests that show a feature really works)

[`QA.md`](QA.md) explains them. `tools/qa_run.c` runs every `.qa` file in `tests/qa` against the real program, each on a fresh vault with fresh config folders.

The script engine (`src/ui/qa.c`) drives the program through the accessibility tree:

- it finds controls by their names and clicks them with real mouse events;
- it types and runs commands;
- it checks the tree, the files on disk, the open tab, the colours drawn, the frame time and the web addresses handed to the browser (`EXHAUST_URL_LOG`).

There are 38 scenarios. They run in ctest as `qa_scenarios`, with `qa_runner_fails` and `qa_module` beside it. **Write one for every feature you build or fix.** In this period the scenarios found three bugs that every unit test had passed (ISSUES 141 to 143).

## 2. What was built

| Commit | What |
| --- | --- |
| `d1e2cf7`, `280f83c` | The QA runner and its first 14 scenarios; ISSUES 141 to 147 |
| `5aaf5c5` | 144, 147, 77 (a plugin's `vault.rename` rewrites links), 119 (a) (a click on `[[an alias]]`), 69 (`{{date+1d}}`), 70 (setext headings in the composer), 79 (`exhaust.editor.path()`), 111, 30, 33, 57, 48, 49 |
| `ca14678` | The flaky `a11y_atspi` (75) |
| `78869c4` | A long paragraph: idle frame 170 to 2 ms (151, partly); the word count (149); marks around a selection (150); `EXHAUST_FRAME_LOG` |
| `a9b7cdd` | 44, 45, 118 (b), 119 (c), 120 (e), 151 caret moves, and parts of 50, 71, 73, 105, 114 (f), 115 (a) |
| `dc072a8` | A leak at exit (152) |
| `481200c` | Mermaid class marks and notes, state regions (68); PDF page numbers (73); a vault tree change touches only its own node (105); `\overbrace`, `\xrightarrow`, `\not`, `\boxed`, `\substack` (66); plugins in reading mode (79); tooltip of the status bar (115) |
| `ed5b431` | **Preview mode** (GitHub #4, #6 and #7, answered there; ISSUES 153, 132, 66, 83). Away from the caret, live preview hides comments and inline HTML tags and draws inline math. One click opens a web link. A single line break shows as a line break. |
| `4e54907` | PDF links to headings and a repeated table header (73); `align` and `\tag` (66); state notes on their side (68); a canvas card's `subpath` and `[[Note#Heading]]` open at the heading (56); suggestions (114 a); short slides centred (71); 107 (c); system high contrast watched (51); theme files written on a worker (49) |
| `706361a`, `f383d5a` | **Links follow a renamed note reliably** (154; the owner asked for "entirely reliable"). `link_update` defaults to `automatic`; a rename made before the index is ready waits for it; the indexer is held while links are written; every note that names a moved file is read; a Markdown link keeps its `./`. A use-after-free of the inline title, found only by CI's `sanitizers`. |
| `67d91f7` | Round 5, see the list after this table |
| `3f99370` | `a11y_wrapper` averages over 200 ms of CPU, because Windows counts CPU time in ticks of 15.6 ms (155) |
| `3c7119e` | Round 6, see the list after this table |

Round 5 (`67d91f7`) fixed:

- relative wikilinks and `.base` files on rename (154);
- `\color` and `\textcolor` (66);
- bold and italic Mermaid labels (67);
- pie legends that wrap (68);
- `name:` written for a new empty text property (114 b);
- folds in back and forward (120 f);
- the canvas text-card editor at the canvas zoom (56);
- a search box in *Insert template* (69);
- an installed-font list on the Appearance page (118 a);
- radar config (140);
- a property box scrolled into view (107 e).

Round 6 (`3c7119e`) fixed:

- a picker for the note to merge into (70);
- import of text that is not UTF-8 (74);
- the main window's place and size restored (52);
- a right click on a drawn block, and a Format submenu (100);
- folded callouts and progress in the PDF export (73);
- callouts nested in a folded callout (156, new);
- the attachments of a deleted folder (119 e);
- Find on slides and plugin pages (120 c);
- shortcuts for plugin commands (78);
- the fold marker under the pointer (89).

Each row of `ISSUES.md` names its tests. Each fix has a test that was seen to fail with the fix taken out.

**Where the list stands (2026-12-12):** 156 entries:

- 99 fixed;
- 9 partly fixed and 3 mostly fixed;
- 42 open;
- 1 closed and 1 not reproduced.

Most of the open rows are long lists with only a few parts left; each row says which. The rows that need the owner are 96, 98, 40, 124, 145 and 146; do not decide them yourself.

## 3. Behaviour that changed (say so if asked)

- `[files] link_update` defaults to `automatic`; `ask` is still a choice.
- `[appearance] window_width` and `window_height` give the size of a vault's **first** window. After that, the session brings the window back at its last place and size (`[window.<n>] placed`).
- Find in reading mode also works on the slide shown and on a plugin's page. The find bar's count label is named *Find results*.
- The PDF export prints a callout written folded (`[!note]-`) as its title alone.
- An imported Markdown or text file that is not UTF-8 is converted: UTF-16 with a byte order mark, otherwise Windows-1252.

## 4. Traps found in this period

- **Windows CPU time is coarse.** `ex_platform_work_ms` counts in 15.6 ms ticks there. A test that times one short run reads 0 or a whole tick. Repeat the work until enough time has gone by, and compare averages (ISSUES 155).
- **A test that left state behind.** `app_scripts` runs one vault many times, so since 52 a later case inherits the window size of an earlier run. Call `reset_state` before a case that needs a fresh session.
- **Test helpers that do more than their name says.** In `test_panels.c`, `at_offset` puts the caret at the offset, so set a selection *after* calling it. In `test_hotkeys_screen.c`, `count_rows` counts only the built-in table's commands.
- **Tracked files that tests rewrite.** `panels_test_index/index.db-shm` and `index.db-wal` (like `SHOT1` and `SHOT2` before them) change when `test_panels` runs from the repository root. Run `git checkout panels_test_index/` before `git add -A`. The rename tests leave `rename_test_db_*` and `rename_test_vault_*` folders in the root, and `rename_test_db_all/index.db` is tracked: check `git status` before every commit.
- **The background job of a Bash call can be killed.** A full `ctest` started with `&` inside a tool call was cut off at test 188. Use `run_in_background` for the whole command and wait on a marker with Monitor.
- **ASan builds.** Build only the targets you changed (`--target test_x`), run them with leak checks on, and delete `build-asan` afterwards. Delete it with a relative path from the repository root (`rm -rf ./build-asan`): the safety check refuses an `rm -rf` of the session's working directory.
- **SDL's functions under strict C11.** Use `SDL_strdup` and `SDL_free` in `main.c` (plain `strdup` is not declared under `-std=c11`).

## 5. What is not done (and why)

- **The placeholder of an empty note for screen readers** (89). It needs a new property in all three screen-reader bridges (AccessKit's Rust bridge, AT-SPI and the snapshot); that is a slice of its own.
- **The vault manager's fonts** (118 c). It needs a font scan on a thread of its own in that window.
- **An extracted note placed where new notes go** (70). Its relative Markdown links would have to be rewritten for the new folder.
- **Pre-edit styles of an input method** (122 d). SDL's selection range would need to reach the editor.
- **Class namespaces drawn as boxes in Mermaid** (68). The class layout has no clusters, so a namespace's box could cover other classes.
- **GitHub #8** (selection) and **#10** (a link copied from Firefox does not paste) have not been looked at. They are B2 of [`NEXT.md`](NEXT.md).

## 6. What the owner should try by hand (nothing of this period has been)

1. Live preview: away from the caret, no `%%` comments and no `<b>` tags show; inline `$x^2$` is drawn; one click on a web link opens the browser.
2. Rename a note that other notes link with wikilinks, `[[./Note]]`, Markdown links and a `.base` `link("Note")`. Every link should follow at once, even right after the vault opens.
3. Back and forward: fold a heading, follow a link, close the first tab, press back. The heading should still be folded.
4. *Merge current file*: pick from the list. *Insert template*: search the list.
5. Settings, Appearance: *Choose the interface font from the list*.
6. Hotkeys: a plugin's command gets a shortcut that works.
7. Close Exhaust with the window moved and resized, then open it again.
8. Right click: on an equation (it stays drawn), and *Format*, then *Bold*, on a selection.
9. PDF export of a note with a folded callout; the dialog's progress line.
10. Slides: Ctrl+F finds the words of the slide shown.

## 7. What to do next

1. **Read CI first.** Fetch, check that `dev` is at or after `3c7119e`, and read the check runs of the newest commit.
2. **Ask the owner** whether to go on with B1 (the 54 open or partly fixed rows), B2 (GitHub #8 and #10), or the depth slices of M4 (D1 to D12; their state is in [`NEXT.md`](NEXT.md), and several have parts done in B1).
3. **Before the installers (slice 9):** T5 (start time and memory) and an AppImage for the owner's hand test of section 6.
