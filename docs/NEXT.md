# Exhaust: what to build next

Written 2026-11-28 by agent v.08 from `PROGRESS.md`, `ISSUES.md`, `HANDOFF-agent-v.07.md`, the README, `0.1.0.md`, `tests/hunt/README.md` and the CI runs of `4d17c58`, `cb8955f` and `62ad5d3`. It keeps the build rules of `AGENTS.md` and `0.1.0.md` and changes only **the order** (slice 9, the packaging, is split and is the last step of 0.1.0: the owner's order of 2026-11-30) and **what comes after 0.1.0**. **Updated 2026-12-03 by agent v.09:** W3, W4 and W5 are done (with W1 and W2 of agent v.08, W1 to W5 are done), T1 and T4 are done; **nothing else here is started.** **Updated 2026-12-04 (W7 and W8, a later session):** W7 (fonts and the text size; CI green, run 47439859597) and W8 (links the way you ask; CI to be read) are built; W9 is left. **Updated 2026-12-04 by agent v.10:** W6 is done too (W1 to W6; CI green on all ten jobs, run 47426730119), with the SVG icons, tooltips for every icon button and the sidebar handle and focus bar polish ([`handoff3.md`](handoff3.md)); W7 to W9 are left. The recommended next slice is still **T2**, now with a longer list (see [`handoff3.md`](handoff3.md)). The user says "go" to a slice and only that slice is built. A slice that needs the owner's yes is marked **owner**.

## 1. Where things stand

- 62 of 67 rows are built; W1 to W7 of M2 are built; 187 tests, about 77,200 lines of C and headers, 221 commands, a Release program of about 17 MB (budget 25 MB for the install; CI's `size` job passes on every push).
- **Nobody has used most of it.** The user hand-tested slices up to 4d and a few things after. Everything from 5b on (graph options and dragging, canvas, Bases, media, math, Mermaid, PDF export, importers, settings, hotkeys, themes, workspaces, pop-outs, plugins) and everything from 2026-11-28 on (typing helpers, drawn blocks, the writing area, W1 to W6: wrapped headings, the tab strip, the context menu, numbered lists, editing a drawn table, the properties, and the SVG icons and tooltips) has been seen only through scripted runs and screenshots (the user did see the AppImage of an earlier build and reported the purple bar, an icon and a handle from screenshots).
- **Windows and macOS have only ever run in CI.** The native watchers (7i), the screen-reader adapters (7h), the clipboard, drops, file dialogs, trash and fonts folders there are unseen on a real machine.
- **Two README promises have no test:** warm start under 1 second and memory under 200 MB on the performance vault. `release_checks` (0.1.0.md, 9d) does not exist.
- **CI is steadier:** the last three pushes (W3, W4, W5) were green on all ten jobs the first time. The earlier flaky timing tests and `plugins_page` under the sanitizers (ISSUES 92 and 94) still need many more green pushes before they are closed. **A run takes about 30 minutes and the `sanitizers` job finishes last** (`gh api` reads it now: the GitHub MCP tools were retired on 2026-12-01).
- **The writing area is the product and is still thin in places:** what W1 to W6 closed (wrapped headings, the tab strip, the right-click menu and spelling suggestions, lists that renumber, tables that can be edited where they are drawn, properties you can edit where they are drawn) is only tried by scripts; what is left was fonts that do nothing (W7), the link format and the settings that nothing reads (W8) and find in reading mode (W9), which are now built as well (ISSUES 47, 85, 88, 89, 100, 107, 110, 114, 115, 118 to 120).
- `tests/hunt/` (17 programs, written to break things) was run by another session on 2026-11-28: 16 of 18 failed at first, 16 pass after its fixes (ISSUES 95); 96 to 98 are open.

## 2. How the order was chosen

1. **Trust before features.** A crash in a file format and a README promise nobody measured come before anything new.
2. **Put it in the user's hands early, package last.** The user finds the real bugs by hand, so a build to try (T2) comes before the long editor work and the user's feedback loop runs while the next slice is built. The installers for the three systems are the last step of 0.1.0 (M4): the program is complete before it is packaged.
3. **The writing area before the long tail.** Typing is most of what anyone does. Slices are ordered by how soon a writer hits the gap, then by cost.
4. **Release when it is good to write in, not when the table is empty.** 0.1.0 is M1 to M4, with the installers last. What the README promises but the program only half does goes into 0.2.0; features marked *(later)* or *(optional)* into 0.3.0.
5. **Detail near, sketch far.** M1 to M4 are specified like `0.1.0.md`; M5 and M6 are one line each and are re-planned at the review points (section 8).

## 3. At a glance

| Milestone | What it gives | Slices | Rough size |
| --- | --- | --- | --- |
| **M1 Trusted** | what exists is true: fuzz crash fixed, a build for the user to try, hunt tests run, CI steady, the two promises measured | T1 to T5 | 8 to 12 sittings |
| **M2 Good to write in** | the editor gaps a writer meets in the first hour | W1 to W9 | 15 to 20 |
| **M3 Complete for 0.1.0** | add-on package against real PDFium and libmpv, screen reader and IME passes | R1 to R3 | 4 to 6 |
| **M4 Installable and tagged (last)** | AppImage, Windows zip and macOS dmg from CI, tried on real machines, the release checks, the tag | I1 to I5, R4, R5 | 8 to 11 |
| **M5 0.2.0 Depth** | the README's features, made as good as their wording | D1 to D12 | many |
| **M6 0.3.0 Reach** | the *(later)* and *(optional)* features, and the Android port | X1 to X10 | many |

A sitting is one agent session. Slice 9 of `0.1.0.md` becomes **I1 (9b), I2 (9a), I3 (9c)** and **R1 and R4 (9d)**, with R1 in M3 and the rest in M4; its "Done when" lines stay the contract.

## 4. M1 Trusted

### T1. The Bases `groupOrder` overflow (ISSUES 93)
- **Status (2026-11-28): done** (`825af18`, with ISSUES 99 in `5ab6695`; CI green).
- **Scope:** `src/base/base.c` near line 638. ASan: heap-buffer-overflow, write of 8 bytes, 0 bytes after the 96-byte `ordered` array (12 rows), `base.c:652`, found by `fuzz_base` (crash input `crash-6a130743...`, artifact `fuzz-crashes` of run 46106714545). The code copies a group's rows every time a `groupOrder` entry matches it, so an entry named twice (or `null` twice) copies them twice, `at` passes `nrows`, and then `nrows = at` is used for `rows` as well. Show each group once; read the rest of `ex_base_run` and the layouts for the same shape.
- **Done when:** a new case in the base tests with a repeated entry fails with the fix taken out and passes with it; `fuzz_base` runs 60 s clean; ISSUES 93 is moved to fixed.
- **Size:** S.

### T2. A build to try, round 1 (the user's hand test) **owner**
- **Status (2026-12-04): not started, and the most useful thing to do** (the user was asked on 2026-12-04 and had not answered): `handoff3.md` section 6 has the list with W1 to W6, the icons, the tooltips, the handle and the focus bar added to the items below. **Also in this slice:** make the CI `build` job upload its install folder as an artifact for Windows and macOS (see section 6 of this file), so the user can run them on a real machine before the installers exist.
- **Scope:** a Release AppImage of `dev` (recipe in `AGENTS.md`; the owner has to allow the downloaded `appimagetool`) and a short list for the user, each item "do this, expect that":
  1. New note: Ctrl+N, a name, Enter, a few lines.
  2. Write a page: lists with Enter and Tab, brackets and quotes, a long heading that wraps, scroll with the wheel and the bar.
  3. A table, a `$$` equation, a `mermaid` block, a picture on its own line and the properties, drawn in live preview; click into each.
  4. Drop a file and paste a picture into a note.
  5. Graph: open it, the gear panel, drag a node, the local graph.
  6. A canvas with a card, an arrow and a group; a base with two views.
  7. Settings: search, three pages, Hotkeys, Theme, Plugins; Export to PDF; an import.
  8. Split a pane, open a pop-out window, save a workspace, move a note to the right sidebar.
  9. Open a `tools/gen_vault` vault (5,000 notes): how do start, typing, search and the graph feel?
- **Done when:** the user's findings are numbered in `ISSUES.md` and this plan has had its first review (section 8).
- **Size:** S for the agent, the user's own time for the list. Run T3 to T5 while the user tests.

### T3. Run `tests/hunt/`
- **Status (2026-11-29): largely done by another session** (`cce81b6`, ISSUES 95: plugin sandbox, vault paths, parsers; 16 of 18 pass). What is left of T3: the open ISSUES 96 (a rename can re-point other wikilinks: the owner decides), 97 and 98; the two tests that still fail; and whether the clean ones join `ctest` (the last clause of *Done when*). **Scope as first written:** build and run as in `tests/hunt/README.md`, in three sittings: **(a) data safety** (`hunt_buffer`, `hunt_journal`, `hunt_vault`, `hunt_settings`, `hunt_ini`, `hunt_index`, `hunt_import`: the hard rules of `AGENTS.md`), **(b) formats** (`hunt_markdown`, `hunt_unicode`, `hunt_find`, `hunt_extract`, `hunt_html`, `hunt_canvas_yaml`, `hunt_expr`, `hunt_datefmt`), **(c) the rest** (`hunt_plugins`, `hunt_queue` under ThreadSanitizer, `hunt_static.sh`). Release first, then the ASan subset. Each FAIL or SPEC is one of three things (README of the hunt tests): fix the bug in the owning code and copy the case into `tests/`; fix a wrong expectation and say why in the commit; ask the owner when the documents and the code disagree. A bug that can lose typed text or write outside the vault is fixed before the next sitting.
- **Done when:** every hunt test has been run; every FAIL and SPEC is resolved; every SUSPECT is dropped or made a FAIL; findings are in `ISSUES.md` with their seeds; the tests that pass join `ctest` with `HUNT_QUICK=1` so they stay passing.
- **Size:** L (three sittings).

### T4. CI you can trust
- **Status (2026-11-30): all parts are done; CI has to confirm them over several pushes.** (d) the frame tests leave SDL's copy of the vertices out of their limit and print their thread usage, and the CI `build` job is Release (ISSUES 94); (a) the cause of `plugins_page` was found and fixed: a stale settings page, not the plugin runtime (ISSUES 92); (b) the stopped `sanitizers` job: its build had no limit on parallel jobs, now `--parallel 4`; (c) the macOS test step is 13.3 min after the Release change; `search_perf` counts work and compares with a baseline read; no other test limits wall-clock time. **Scope:** **(a)** ISSUES 92: build `test_plugins_page` with ASan and with TSan and run it 200 times; read `do_enable` and `apply_state` in `src/plugins/plugins.c` for a race between the plugin thread's state and the snapshot the page reads (do not lengthen the wait). **(b)** The `sanitizers` job ends without finishing its build on some pushes (ISSUES 84, 92): build only the tests that gain from it, or split it in two jobs, or use `-g0`; print `df` and memory. **(c)** The test step takes about 14 min on Linux and 23 min on macOS (4 on Windows): find the slowest tests (`graph_frame` 45 s, `graph_perf` 15 s, ISSUES 32) and give them a label so a quick job runs without them. A slice's CI result arrives faster, and every later slice benefits. **(d) ISSUES 94 (found while T1 was read):** `graph_frame` and `frame_budget` failed again on Linux with the CPU-time measure (the canvas's 5,000 cards fitted: 206 ms against 60, about 17 times its local time) and `search_perf` failed on Windows against a wall-clock limit of 100 ms: find what the canvas frame's CPU time contains on the runner (does it include the software renderer's queued work?), move `search_perf` to counting work or CPU time, and audit the other tests that read a wall-clock timer. Never raise a limit.
- **Done when:** `plugins_page` passes 200 runs in a row under ASan and the cause is written in ISSUES 92; the `sanitizers` job finishes on five pushes in a row; the macOS test step is under 15 min or the reason it cannot be is written down; `graph_frame`, `frame_budget` and `search_perf` pass on ten pushes in a row on all three systems.
- **Size:** M.

### T5. Measure what the README promises
- **Status (2026-12-03): not started** (`release_checks` does not exist; the 1 s start and 200 MB promises are unmeasured). Do it before M2 ends.
- **Scope:** write `release_checks` now (`0.1.0.md` 9d asks for it and nothing exists): start `exhaust` on the default `tools/gen_vault` vault with a warm cache through `EXHAUST_SCRIPT`, and report time to the first frame, peak memory after a note and the graph are open, CPU used over 5 idle seconds (caret blink and wake-ups), the cold index build time, and the size of a Release install. Run it on a 20,000-note vault too, to learn the slope. Linux gates on the limits (1 s, 200 MB); Windows and macOS only report until their first numbers have been read.
- **Done when:** the numbers are written in `PROGRESS.md`; `ctest -R release_checks` passes on Linux. **If a number is over its limit, a slice that fixes it goes in front of M2:** this is the one place where this plan says stop and re-order.
- **Size:** M.

## 5. M2 Good to write in

Ordered by how soon a writer meets the gap. Each slice adds a case to `long_names` for any new screen, a case to `frame_budget` for anything that can be big, and updates the accessibility dump when widgets change. Anything that changes how the text looks is shown to the user as a screenshot first (ISSUES 89 was not).

| Id | Slice | Scope | Done when | Size |
| --- | --- | --- | --- | --- |
| W1 | **Headings and rows** (done 2026-11-30, CI green on all ten jobs, run 46354277292; the leftovers of ISSUES 89 remain) | A heading that wraps to a second row is too tight (ISSUES 89); a heading whose status changes by an edit of another line (a fence opened above it) keeps its old rows; the placeholder and scroll bar leftovers of ISSUES 89. | `test_wrap` cases for a wrapped level 1 to 3 heading and for the fence case; the user sees a screenshot | S |
| W2 | **Tabs that cope with many tabs** (done 2026-11-30, CI green on all ten jobs, run 46362214010; `docs/formats.md`, *The tab strip (W2)*) | A full tab strip clips (ISSUES 43): scroll it, shrink tabs to a minimum, a chevron menu of the hidden ones, the active tab always in view, a keyboard route (switch tab by number and by menu). | `workspace_layout_panes` and `long_names` with 30 tabs in a 400 px pane; accessibility dump lists every tab | M |
| W3 | **The editor's context menu and spelling suggestions** (done 2026-11-30, CI green on all ten jobs, run 46366852842; `docs/formats.md`, *The context menu (W3)*) | A right-click menu in the editor, the reading view and the title: cut, copy, paste, paste as plain text, select all; spelling suggestions, *Add to dictionary*, *Ignore*; for a link: open, open in a new tab, copy; reached from the keyboard too (Menu key, Shift+F10). The dictionary lacks "callout" and similar. **As built:** *Open in new tab* is not a separate entry (a note always opens in a tab of the active pane, so it would be the same as *Open link*); the reading view has no selection, so its menu is the link entries and *Edit this note*; the dictionary got `callout`, `backlink`, `wikilink`, `frontmatter` and their plurals. | scripted right-click test; the menu is in the accessibility tree; `spell_editor` has the pick case | M |
| W4 | **Lists and typing leftovers** (done 2026-12-01, CI green on all ten jobs, run 46553319763; `docs/formats.md`, *Typing helpers*; ISSUES 85 mostly fixed) | Renumber a numbered list after Enter, indent, outdent and delete; Enter with several cursors; `'` rules; the caret after an unclosed fence is code; an IME commit is never paired. | `smart_typing` cases that fail without the change | S to M |
| W5 | **Tables you can edit where they are drawn** (done 2026-12-02, CI green on all ten jobs, run 46819615528; `docs/formats.md`, *Editing a drawn table (W5)*; ISSUES 88 mostly fixed) | Click into a drawn table and type in a cell; Tab, Shift+Tab and Enter move between cells (a new row at the end); a find match or selection is highlighted over a drawn block; Up and Down pass through a block line by line; line numbers for a block's lines. The text on disk changes only by the edit. | `live_blocks` and `app_scripts` cases for each; `frame_budget` 750 blocks still inside its limits | L |
| W6 | **Properties you can use** (ISSUES 88; README Properties) **(2026-12-04: CI green on all ten jobs, run 47426730119; leftovers: ISSUES 107, 110, 114; W6a done: properties in reading mode, `reading_props`; W6b done: typed editing of a value, the checkbox, remove and add where the table is drawn, `prop_edit`; W6c done: chips for a list; W6d done: a calendar for dates, reusable by D7; W6e done: suggestions of names and values from the vault. W6 is complete)** | Typed editing of a property in live preview (text, list as chips, number, checkbox, date, date and time, link) with a small calendar widget (D7 reuses it); add and remove a property; suggest keys and values from the vault; show the properties in reading mode. YAML is edited as text and never reformatted (hard rule). | `props` and `live_blocks` cases; `hunt_extract` stays green | L |
| W7 | **Fonts that work** (ISSUES 47; **built 2026-12-04, CI green on all ten jobs, run 47439859597**; `docs/formats.md`, *Fonts (W7)*; gaps in ISSUES 118) | `font_size` applies live (today only at start); the three font settings and the theme's `fonts.*` tokens reach the editor, the reading view, the widgets and code (system fonts, fallback, metrics, shaping cache keyed by font); *Quick font size* with Ctrl+wheel. Remove the *Not in this version* rows as each works. | a test that changes each setting and checks the next frame's glyph metrics; `frame_budget` unchanged; the README's "any font installed on the system" is true | L |
| W8 | **Links the way you ask** (ISSUES 47, 83; **built 2026-12-04, CI green on all ten jobs in run 47450835152**; `docs/formats.md`, *Links the way you ask (W8)*; gaps in ISSUES 119) | `use_wikilinks`, `link_format` (shortest, relative, absolute) honoured everywhere a link is written (the `[[` list, drops, pastes, the composer, the Backlinks *Link* button); `always_focus_new_tabs`; `delete_attachments`; bind *Insert attachment* with a file dialog. | `link_format` test over every writer; `app_scripts` cases | M |
| W9 | **View state that should stay** (**built 2026-12-04, CI green on all ten jobs, run 47450835152**; `docs/formats.md`, *View state that stays (W9)*; gaps in ISSUES 120) | Find in reading mode (the README says it is missing); folds saved in the session (3c said "a later version may add a key": add it to `formats.md` first); a callout's fold state. | `find_reading`; `session_restore` with folds | M |

## 6. M3 Complete for 0.1.0

What the program still owes before it is packaged: the PDF viewer and the video player against the real libraries, and the passes that need a person on each system. R2 and R3 need a runnable Windows and macOS build before the installers exist: the CI `build` job should upload its install folder as an artifact (a zip of the plain build, not an installer; a small step to do when the first of these passes is wanted).

| Id | Slice | Scope | Done when |
| --- | --- | --- | --- |
| R1 | **Add-on package and the real libraries (9d, first half) owner** | CI builds PDFium and libmpv from pinned, checksummed upstream releases and uploads the package; `pdf_viewer`, `pdf_private` and `mpv_loader` run against the real libraries there; the owner installs it on top of a build and checks a PDF (and that it makes no request) and a video by hand. Then the fix round for ISSUES 62 and 63: both were written from headers and tried only against stand-ins written by the same hand. | the three tests pass against the real libraries on all three systems; the owner's check is recorded |
| R2 | **Screen reader pass (owner and agent)** | The user reads the program with Orca, NVDA and VoiceOver from a short script the agent writes; fix round for ISSUES 53 and 75: rows that can be pressed, set text and scroll routed, the quadratic node search. | the maintainer checklist line is ticked for each system |
| R3 | **Input method and clipboard pass (owner and agent)** | Type Chinese, Japanese and Korean with an IME in the editor and the title on each system; copy and paste with other programs (text, rich text, pictures); fix round. | the checklist line is ticked; `smart_typing` has the IME-commit case |

## 7. M4 Installable and tagged: the last step **owner** (slice 9 needs the user's go)

**Last, by the owner's order (2026-11-30): the program is complete before it is packaged.** Each job builds from a clean checkout, uploads the package as an artifact the user can download, and runs a smoke test. **The cost of this order:** Windows and macOS have only ever run in CI, and what a real machine shows (I4) now comes at the end; R2 and R3 (M3) are the first time a person uses them, which is why they get a plain build artifact. `0.1.0.md` lists 9d after 9a to 9c; R1 (the add-on package, M3) depends on nothing in the installers, so it comes before them.

- **I1. Linux AppImage (9b).** CI job `package-linux`: the manual recipe made repeatable, built on an older Ubuntu so it runs on older glibc; a `.desktop` file with the file types and no change of the default application (`ex_platform_integration_set` never sets one); the smoke test runs it with the dummy video driver, opens a vault and quits. Also run once on Wayland and on X11 by hand. **Done when:** 0.1.0.md 9b. S to M.
- **I2. Windows zip (9a).** Job `package-windows`: check that the program is a GUI program with no console window (1a-i noted a console would show; no `WIN32` or subsystem setting was found in `CMakeLists.txt`), a manifest for high DPI and UTF-8, the file association through the platform layer, the smoke test. Unsigned (SmartScreen will warn; the README says so). **Done when:** 0.1.0.md 9a. M.
- **I3. macOS dmg (9c).** Job `package-macos`: an `.app` bundle with `Info.plist` (document types; the `exhaust:` scheme only if decision 3 says so), Apple Silicon only unless decision 4 changes that (lib-Peep's x86-64 code is ELF only and CMake refuses Intel Macs), unsigned (Gatekeeper will warn). **Done when:** 0.1.0.md 9c. M.
- **I4. A build to try, round 2: Windows and macOS (the user's hand test).** One list of the things only a real system shows: a change made outside is noticed within a second (watchers), drop a file and paste a picture and rich text, the folder and file dialogs, delete to the system trash, the system fonts and an emoji, a high-DPI screen, Ctrl against Cmd, typing with an IME, the screen reader's first words (Narrator or NVDA; VoiceOver). **Done when:** findings are in `ISSUES.md`.
- **I5. Platform fix round.** Fix what I4 found, starting with ISSUES 54 (the first run of the native watchers) and lib-Peep on Windows and macOS (ISSUES 61). Sized by the findings; a bug in lib-Peep is fixed there and given back (AGENTS.md).
- **R4. Release checks and the facts (9d, second half).** `release_checks` becomes a gate on all three systems; the install size is written down (the last figure, 15,020 KB, is from before 2026-11-28); dependency licenses confirmed in the README table; the version moves off 0.0.0 (`CMakeLists.txt`, README title); `docs/0.1.0.md` brought up to date (it was not touched in v.07); the known gaps become a list in the release notes. **Done when:** 0.1.0.md 9d; `tools/check_size.sh` under 25 MB
- **R5. Tag v0.1.0.** The checklist in `0.1.0.md` ticked; a pull request from `dev` to `main` (only the owner merges; never push to `main`). **Done when:** tag exists; the pull request is open

## 8. Review points

The plan is wrong where it guesses. Stop and re-plan at: **after T2** (the user's first list changes the order of M2), **after T5** (a missed budget goes first), **after M2** (what was learned about the editor decides D and X), **after M3** (a last look at the whole program before it is packaged), **after I4** (a bad day on Windows or macOS moves I5 up), **after R5**. Re-planning is editing this file in the same commit as the slice that caused it.

## 9. M5 0.2.0 Depth

The README's features, made as good as their wording. Sketches; each gets a full spec at the review after R5. Roughly in the order a user meets the gap.

| Id | Slice | Sketch (ISSUES) |
| --- | --- | --- |
| D1 | PDF export that prints every script | fallback fonts for CJK, emoji, Arabic and Hebrew, HarfBuzz shaping and kerning, an outline, internal links, page numbers, repeated table header (72, 73); a multilingual note exports with no `?` |
| D2 | Bases without YAML | Sort, Group, Filter and Properties menus, a search box, *New* with the view's defaults, drag to reorder views and columns, resize columns, editable cells, keep YAML comments by editing the text in place (58, 59) |
| D3 | Embeds that show their content | a PDF page or a video frame inside the note, an audio position bar in the note, list embeds, nested quoting; optional external images stay off by default (64) |
| D4 | Living in a synced folder | the README says any file-sync tool syncs a vault: ignore `.sync-conflict`, `.tmp` and `~` files, conflict copies, a note replaced by a sync tool mid-edit, tested with a tool that renames over files; journal and session stay out of the vault (already) |
| D5 | Math and diagrams in a paragraph | inline math drawn in live preview with a line that grows (66); equation numbers, `align`, `\tag`; Mermaid curved links, `classDef`, `style`, `linkStyle`, `title`, gantt date formats and weekends (67, 68) |
| D6 | Plugins grow up | read the index, links and properties; `vault.rename` that updates links (77); shortcuts for plugin commands; panes saved with the session (78); plugin settings pages; views and file types as the README promises; two example plugins; every function in `formats.md` first with its permission test |
| D7 | Daily notes calendar and pickers | the calendar view the README lists, `{{date}}` offsets, a searchable template picker shared with the composer's "note to merge into" (69, 70), reusing W6's date widget |
| D8 | Canvas to the end | export as image, group background, follow a card's `subpath`, Markdown in text cards, the ISSUES 56 list |
| D9 | Importers you can trust | a preview of what an import will do, an undo (a list of what it made), a single-file chooser, encodings (74); then the *(later)* importers by demand (Evernote, Notion, Google Keep, Apple Notes) |
| D10 | Panes and pop-outs to parity | pop-outs with the pane menu, find bar, dialogs and status bar, tabs between windows (52); stacking views vertically (GitHub issue 1); *Move to right sidebar* in the tab menu (44); the main window's place restored |
| D11 | A design pass | every screen in light, dark and both high-contrast themes at 100, 150 and 200 percent and at narrow widths against `screenshots/`; the Midori notebook look the README names; icons from SVG (GitHub issue 3: done 2026-12-04, `data/icons/`); the light theme of ISSUES 33 and 38 |
| D12 | Scale | a 50,000-note vault: start, search that is bounded (18), graph layout and draw, the status bar's word count on a worker (51); only if T5's slope says it matters, otherwise later |

## 10. M6 0.3.0 Reach

Things the README marks *(later)* or *(optional)*. Each is a feature of its own; the order is by value. Every network feature is off by default and listed by name in `stubs_disabled`.

| Id | Slice | Sketch |
| --- | --- | --- |
| X1 | Command line and `exhaust://` | open a note, search, create; **a link that would write a note asks first** (hard rule: notes are written only by a user action) |
| X2 | Languages | a strings table and a `language` setting, English plus one translation, right-to-left layout and caret (`rtl`), more spelling dictionaries |
| X3 | Vim mode (8a) | key-sequence tests, off by default, no added latency for normal typing |
| X4 | Web clipper (`extras/clipper/`) | a JavaScript extension for the user's own browser; how it reaches the vault needs a design (a URI from X1, or a file written to a folder) |
| X5 | Audio recorder | record into a note; microphone permission on macOS; WAV written by our own code |
| X6 | The window shell | window frame styles, native menus, translucency on macOS, settings in a new window, a custom program icon, the slow-start notice, hardware acceleration |
| X7 | Optional network features | manual update check, the community directory, external images, map tiles for Bases, each behind its own switch with a test that allows exactly those calls |
| X8 | Emoji and scripts | COLR v1 color emoji (not drawn today), complex-script checks |
| X9 | Signing and notarization | Windows code signing, macOS signing and notarization; needs the owner's certificates |
| X10 | Android port (README, *Future goals*) | an Android platform layer in `src/platform/` (files, watcher, trash, clipboard, packaging) and a touch-first interface (phone layout, on-screen keyboard, touch selection, scroll and zoom) with the same vault format, privacy and accessibility; large, and best started after 0.2.0. Until then, new platform code goes behind `src/platform/` so it stays possible |

## 11. Decisions for the owner

Each has a recommendation; the plan assumes it until told otherwise.

1. **What 0.1.0 holds.** M1 to M3, then the installers and the tag as the last step (M4). The alternative is the installers after M2 (a rougher 0.1.0 sooner; M3 becomes 0.1.1).
2. **Settled by the owner, 2026-11-30: packaging is the last step.** Slice 9 (I1 to I3) is not started until M1 to M3 are done. Open within that: does "last" mean the end of 0.1.0 (this plan's reading: D and X are 0.2.0 and 0.3.0, and each ends with a run of the same packaging jobs) or after D and X too (then 0.1.0 would not ship until they are built)?
3. **`exhaust://` registration.** `0.1.0.md` 9a to 9c say "file association and URI registration", but 8c made the URI a stub that does nothing. Recommended: register file types now (no change of the default application), register the scheme only when X1 exists.
4. **Intel Macs.** lib-Peep's x86-64 code is ELF only, so CMake refuses them. Recommended: Apple Silicon only in 0.1.0, written in the release notes; fix lib-Peep's Mach-O build later.
5. **Fonts before 0.1.0 (W7).** The README says any installed font can be chosen. Recommended: yes, W7 is in M2.

## 12. Left out on purpose

The README's **Non-goals** (web viewer, mobile apps other than the Android port of *Future goals* (X10), accounts and licenses, a hosted Sync or Publish server, PDF annotation, Obsidian's JavaScript plugins) and **Sync, shared vaults and publishing**, which stay labelled stubs: any file-sync tool already syncs a vault, and D4 makes that claim true. Nothing here adds a web view, a JavaScript engine in Exhaust, or a network request that is on by default.

## 13. Rules that do not change

`AGENTS.md` stands: C only, one slice at a time, a test that is seen to fail first, ASan and UBSan with leak checking before a push, CI green on all three systems before the next slice, `formats.md` before a new name, the 16 ms input and frame budgets, nothing typed is ever lost, nothing in a note is rewritten that the user did not edit. Each slice gets a row in `PROGRESS.md` when it starts and its honest gaps when it ends.
