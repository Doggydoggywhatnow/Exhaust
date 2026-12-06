# Handoff 4: agent v.11 (W7, W8, W9, R1 to R3, the plan changes and GAPS.md)

Written 2026-12-05 by **agent v.11**, a Claude session working in the cloud on the `dev` branch of this repository (one long session over several context windows, 2026-12-04 to 2026-12-05). **A newer handoff exists: [`handoff5.md`](handoff5.md) (agent v.12: R1 finished, T3, T4, the ASan round).** It follows [`handoff3.md`](handoff3.md) (agent v.10), which is **not overwritten**: the owner asked for "a handoff3.md", but that file already holds agent v.10's handoff and `AGENTS.md` points at it, so this is the next in the sequence, `handoff4.md`. If you wanted the other name, rename it and fix the pointer in `AGENTS.md`.

Read first, in this order: `docs/PROGRESS.md` (the top bullets), this file, [`GAPS.md`](GAPS.md) (the review of what is missing), `docs/NEXT.md` (the order of work), `docs/ISSUES.md`, `docs/HANDTEST-R1-R3.md`, then `handoff3.md` and `handoff2.md` as before. **The owner's own reports and requests are now GitHub issues** (`gh api repos/Doggydoggywhatnow/exhaust/issues`, numbers 1 to 8 on 2026-12-05); `ISSUES.md` keeps the problems the agents find.

## 1. What the owner asked, in order, and what came of each

1. "remain only on the dev branch, commit directly to dev, don't make new branches" (standing). Everything below is on `dev`; nothing was pushed to `main`; no pull request was made.
2. "update the branch", "read handoff3.md and the docs", "read all of progress.md and issues.md and the code for the next W slices". Read.
3. **"start on W7"** (fonts that work): built and pushed, `e1206f5`, CI green on all ten jobs (run 47439859597).
4. **"start on W8"** (links the way you ask): built and pushed, `1a7cfe9`. Its first CI run was red on macOS and the sanitizers for a reason that was not code (see section 4, `app_scripts`); the same code is green in the run of `d0c77c1` (47450835152).
5. **"start on W9"** (find in reading mode, folds saved, a callout's fold state): built and pushed, `d0c77c1`, CI green on all ten jobs (run 47450835152).
6. "what's next": answered (T2 first, then the order of `NEXT.md`).
7. "what will R1 to R3 provide": answered in chat (proof against real libraries, screen readers and input methods, not new features).
8. **"do the speed promises at the end, just before packaging; update the docs"** and **"before them, intensive debugging through the long list of issues; add that too"**: done in `NEXT.md`, `PROGRESS.md`, `ISSUES.md`, `0.1.0.md`, `handoff3.md`, `AGENTS.md` (commit `4f0421b`). The end of M3 is now **R1 to R3, then B1 (debugging round over all of `ISSUES.md`), then T5 (`release_checks`, the 1 s start and 200 MB promises), then the installers**.
9. **"run through R1 to R3, one after another if possible"**: done as far as a cloud session can go (section 3).
10. **"critique the featureset against Obsidian using the help export"** (`obsidian-help-pages.zip`, 179 pages, not stored in the repository): answered in chat, then **"expand on gaps 2 and 4"** and **"add a lengthy GAPS.md"**: `docs/GAPS.md` (`689e405`).
11. "did you incur any new issues adding R1 to R3?": yes, two, found by reading CI and my own code (section 5), fixed or recorded.
12. This file and the doc updates.

## 2. W7, W8, W9: what was built, specifically

The rows in `PROGRESS.md` and the specs in `docs/formats.md` are the long version; this is the map.

**W7, fonts (`e1206f5`).** `font_interface`, `font_text` and `font_mono` name a family for each of three roles; the theme's `fonts.*` tokens are the fallback; a live `font_size`; Ctrl and the wheel change it (`quick_font_size`, on by default). Files: `src/text/font.c` (font roles, `ex_font_role`, `ex_fontlib_generation`), `include/exhaust_text.h`, `src/settings/settings.c` (`ex_settings_is_written`: the setting counts only if a file writes it, so a theme's font can win), `src/main.c` (`apply_fonts`), `src/ui/editor*.c`, `reading_view.c`, `panes.c` (the tab strip's `fit_key`), `diagramdraw.c`, `settings_rows.c`; test `tests/test_fonts.c` (plus `test_settings.c` and `app_scripts.sh` cases). **Traps** (in `AGENTS.md`, *Fonts*): Clay caches measured text by text, size and font id, not family, so a family change needs `ex_ui_fonts_changed`; anything that keeps layout must key it by `ex_fontlib_generation`. Tooltips had drawn in the text font; they now use the interface role.

**W8, links (`1a7cfe9`).** `use_wikilinks`, `link_format` (shortest, relative, absolute), `always_focus_new_tabs` and `delete_attachments` were stubs and now work; the command *Insert attachment*. `include/exhaust_linkwrite.h` and `src/index/linkwrite.c`: `ex_linkfmt_link` writes link text from a list of the vault's paths and **checks the text finds the file** with an in-memory twin of the index's resolver (`ex_linkfmt_resolve`); the two resolvers must be changed together (the test `link_format` compares them on 630 combinations). The editor asks a link-format hook only when a suggestion is chosen. `src/index/attached.c` (`ex_index_attached_only`) and the job `QJ_ATTACHED` decide which attachments a deleted note owns; `fileactions.c` has the three-button question. `host_open_linked` in `main.c` honours `always_focus_new_tabs` for links, the graph, canvases and bases. Tests: `test_linkwrite.c` (new), `test_panels.c` (the delete flow is asynchronous now: it pumps), `test_smart.c`, `test_long_names.c`, six `app_scripts` cases.

**W9, view state (`d0c77c1`).** (1) **Find in reading mode**: `ex_readingview_set_find` and friends in `src/ui/reading_view.c` build the searched text from the text ops after each layout (only while a find is open), keep matches while the text is the same, draw bands in `draw_page` (`find_draw`) and scroll only when the match is off screen (`find_reveal`); `src/ui/findbar.c` takes an editor **or** a reading widget as target (`rv(fb)`, `ed(fb)`), no replace row on a page; `main.c` has `a->reading` and `has_findable`. (2) **Folds saved**: `ex_editor_folded_lines` and `ex_editor_set_folded_lines` (header lines), `ExTab.folds` and `ExTab.callouts` with `ex_ws_set_tab_view_state` and `clean_list` in `src/workspace/workspace.c`, captured in `capture_tab_state`, applied in `make_content`. (3) **Callout state**: `reset_closed` gives each callout a key (FNV-1a of type, title and the number of equal earlier callouts) and keeps the reader's toggles (`CalloutOvr`) across edits, mode switches and restarts. Tests: `find_reading` (new, `tests/test_find_reading.c`), cases in `reading_mode_folding`, `session_restore`, and the new test `app_scripts_view` (three real-program cases). **26 deliberate breakages were each seen to fail a test** (the method is in section 6).

## 3. R1 to R3: what was built, specifically (`808e353`, `048ecf5`, `d89f029`, `4be6edf`)

**R1, the real libraries.**
- `tests/test_mpv_real.c` (`mpv_real`): writes its own `.y4m` video (ten red, ten green, five blue frames) and a `.wav`, and checks the player against a real libmpv: the 15 functions resolve, size and duration, frames at the size asked for in the right colours and opaque, seeking, play to the end, an audio file, a file that is not media, a file that is not there, a playlist naming an address on the loopback (**a listener checks nothing connects**), open and close again and again. **It found and fixed three bugs in `src/media/mpv.c`**: (a) with `keep-open` a real libmpv sends no end-of-file event, it pauses on the last frame and sets `eof-reached`, so the end was never noticed (the stand-in sent the event); (b) no sound device made an audio file fail (`audio-fallback-to-null` is now set); (c) Play from the end sometimes stayed paused at the start (the unpause came before the seek; about one run in four under a slow build; `pump_commands` now seeks first).
- `tests/test_pdf_real.c` (`pdf_real`) and `tests/data/real.pdf` (written by `tools/make_test_pdf.py`, validated with `qpdf` and `pdftotext`): 3 pages (one rotated), title, outline, an address link, a jump, a launch and a form submission, a script, loopback addresses for the privacy check. **It has never run**: see section 5.
- CMake registers both tests only when a library is given (`-DEXHAUST_MPV_REAL_LIB=`, `-DEXHAUST_PDFIUM_REAL_LIB=`); the executables always build.
- CI: the job `addon-real` (Linux with `libmpv2`, macOS with `brew install mpv`) and `tools/fetch_addons.sh` with the pins in `tools/addons.sha256`.

**R2, screen reader.** `src/a11y/a11y_tree.c`: node lookup through a hash table (nodes are separate allocations; a removal swaps the last node into the hole). `src/ui/ui_a11y.c`: the stale-node pass searches a sorted array; **rows of lists and of the file tree can be pressed** (`ex_list_press_row`, `ex_tree_press_row`; new row ids `ROW_BIT | LIST_BIT | widget id | row`: the old ids collided once a widget id passed 65535). `tests/test_a11y_wrapper.c`: a model test of the table against 20,000 random adds, moves and removals, row presses (with widget ids past 65535), and two **ratio** performance tests (so slow runners and sanitizer builds do not matter: 4.9 s of CPU for 60,000 nodes before, 12 ms after). `tests/a11y_client_atspi.c` prints what it sees when it gives up (ISSUES 75). The `build` job uploads each system's install folder as `exhaust-plain-build-<OS>`. **Not done:** the pass with Orca, NVDA and VoiceOver (`docs/HANDTEST-R1-R3.md` is the script), set text and scroll routed, more than 2000 rows.

**R3, input methods.** The composition went to the note's editor whatever had the focus, and the input method's window was placed at its caret: composing in the title, find bar, switcher or a dialog showed the pre-edit text in the wrong place. `ex_ui_set_composition` and `ex_ui_focused_editor` in `src/ui/ui.c`; the end of the main loop in `main.c` places the window at the caret of the focused field of the window the last event was for (`ime_pop`). Test in `test_title_scroll.c`. **Not done:** a real IME on any system (ISSUES 122), ending a composition on a focus change.

**Other changes in that push.** `app_scripts` has `TIMEOUT 600` (it takes about 290 s of mostly scripted waits; W8's cases pushed it past 300 s on macOS and under the sanitizers); the W9 cases live in their own test `app_scripts_view`; `sess_tabs` and `sess_key` find `session.ini` with `find "$work"` (a Mac does not keep it under the XDG data folder).

## 4. The plan as it now stands

`NEXT.md`, section 3 and the M3 table: **R1 to R3** (agent parts done; the owner's passes and the CI read are left), **B1** (new: intensive debugging over every open entry of `ISSUES.md`, in sub-rounds of one theme, each its own green commit; the owner's order of 2026-12-05), **T5** (moved here from M1: `release_checks`, last before packaging), then **I1 to I5** (the installers), R4 and R5. `GAPS.md` is a review, not a plan: it lists 32 gaps, sizes, and where the plan covers each, and proposes pulling the inter-process channel of G19 forward (file association needs it).

## 5. State when I stopped, and what is unfinished

- **HEAD:** see `git log`; the last code commit is `d89f029` (merged as `4be6edf`), then `689e405` (GAPS.md), then this handoff's commit. ctest has **190 tests**; the two real-library tests are not among them unless a library is given.
- **CI (read 2026-12-05 about 22:19 UTC):** for `048ecf5`, `build` on all three systems, `size`, `fuzz` and the four accessibility jobs are green; **`addon-real` is red on both systems**; the `sanitizers` job of that push and the later ones was **not yet read**. Read it first (`gh api repos/Doggydoggywhatnow/exhaust/commits/<sha>/check-runs`).
- **`addon-real`:** its first two runs failed with a 404: the release tag `chromium/8149` (a guess from a library I could not inspect) does not exist. The script now lists the newest releases on a failure; the list showed `chromium/8152` has `pdfium-linux-x64.tgz` and `pdfium-mac-arm64.tgz`, so the script is **pinned to 8152 in the commit that carries this handoff** and has not run since. **Next:** read that run: it prints the SHA-256 of each file as a warning (put the two lines in `tools/addons.sha256`, form `hash  filename`), and it is the first time `pdf_real` and (on macOS) `mpv_real` run. Expect real differences from the stand-in (ISSUES 63): fix the code or the test, never loosen a check without a reason.
- **`pdf_real` has never run.** I had a real PDFium locally (a PyPI wheel) and the session's safety check **refused to run it**; I did not work around that. If the owner allows it, running it here is faster than a CI cycle.
- **Stray files:** `SHOT1` and `SHOT2` in the repository root are **tracked by accident** (since `72e425e`): the `sidebars` case of `tests/app_scripts.sh` runs once with `shot SHOT1` before it rewrites the names, so a run from the repo root rewrites them (my W9 commit had committed modified copies; restored in this one). Remove them from the tree (B1); recorded as ISSUES 123.
- **A trap I met:** installing `libmpv2` system-wide (I did, for `mpv_real`) makes `mpv_loader` and `media_view` fail, because the loader finds the system library in their "without the library" cases. Move `libmpv.so.2` away to run them, and put it back. In CI the library is installed only in `addon-real`.
- **Leaks:** under ASan a real libmpv reports leaks that are inside its own dependencies (allocated while it loads); run `mpv_real` with `ASAN_OPTIONS=detect_leaks=0`; it is not in the sanitizers job.
- **Nothing in W5 to W9 or R1 to R3 has been hand-tested by the owner.** The owner has begun reporting from an AppImage (GitHub issues 1 to 8; #8 is a text-selection bug: the inline title stays highlighted, selecting feels wrong, text drawn repeated on three lines).
- **Two sessions work on `dev`**: another Claude session (it files the owner's reports) pushed while I worked, twice. Always `git fetch origin dev` before you push; if `ISSUES.md` conflicts, keep both sides' rows (it numbered a row 121 that I had also used; I renumbered mine to 122 and it later removed its own).

### What I got wrong, or nearly

- The CI job and the PDFium tag were written without being able to check the release; the job was red on the first two pushes (my own message to the owner had said the tag was a guess).
- The per-event input-method code read `ui->focus` without checking it was in the tree (ISSUES 117's rule); found on review, fixed (`ex_ui_focused_editor`). Nothing crashed.
- Two of my performance tests were first written with absolute limits that the old quadratic code also met (116 ms for 20,000 nodes). They are ratios now, and each was seen to fail when the old code is put back.
- A mutation-checking harness left a source file mutated when I killed it; I restored it from its backup. **Do not `pkill` a harness that edits sources**; let it finish or kill only the child.

## 6. How I worked (tools and habits that paid off)

- **Mutation check every new test**: a tiny Python helper that replaces one expression in a source file, builds one target, runs the test, and restores the file in a `finally`; keep a copy of the file first. 26 for W9, 4 for `mpv_real`, 7 for the a11y work, 1 for the composition routing, all seen to fail.
- **Real program, scripted**: `EXHAUST_SCRIPT` with `shot FILE.ppm` and PIL; for the find bar it showed "1 of 4" and the bands before any test was written. A real run also found the click positions (the find bar shifts the page 44 px down).
- **Local AT-SPI**: `apt install at-spi2-core libatspi2.0-dev libglib2.0-dev dbus pkg-config`, reconfigure, and `a11y_atspi` runs here (asking the client for a button that does not exist shows the diagnostic).
- **OS-packaged validators** for test fixtures: `qpdf`, `poppler-utils` (`pdftotext`, `pdfinfo`).
- **ASan**: build only the targets you need; delete `build-asan` afterwards; run once without `detect_leaks=0` before a push.
- **CI reading**: `gh api repos/Doggydoggywhatnow/exhaust/commits/<sha>/check-runs`, a job's log with `gh api .../actions/jobs/<id>/logs`, search it with `python3 -I`. The `ubuntu-latest` runner is now Ubuntu 26.04.
- **Scheduled checks**: `send_later` for 30 minutes after a push; one such check (`trig_019YUBp8USjLJAfcuxzuKPfE`) is pending and will read the CI of `048ecf5`.
- **The owner** writes very short messages, says "go" or "start on Wxx" to start exactly one slice, and wants documented-behaviour changes stated plainly. When asked "did you incur new issues", the useful answer was a list with evidence, not reassurance.

## 7. What to do next, in order

1. `git fetch origin dev`; read `PROGRESS.md`'s top bullets and the CI of the newest commits (all ten jobs, plus `addon-real`).
2. **Finish R1's CI part**: read the `addon-real` run of the commit that carries this file; pin the two SHA-256 lines; fix whatever `pdf_real` and `mpv_real` show on the real libraries; update ISSUES 62 and 63 with what was verified.
3. Ask the owner to do the hand passes in `docs/HANDTEST-R1-R3.md` (PDF and video with the add-on, a screen reader, an input method, the clipboard) and record findings in `ISSUES.md` or GitHub.
4. **B1** when the owner says go: the sub-rounds, the flaky tests first (ISSUES 92, 94, 75, 111 need many green pushes), the stale *Stubs* paragraph in `docs/formats.md`, `SHOT1`/`SHOT2`, and GitHub issues 1 to 8.
5. **T5** (`release_checks`), then **I1 to I5**.
6. Put the decisions of `GAPS.md` (G32) to the owner one at a time: CSS theme compatibility, iOS, AI in the clipper, a help vault, translations.

The owner says "go" to every slice and only that slice is built; do not start one they did not name.
