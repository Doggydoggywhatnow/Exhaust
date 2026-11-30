# Handoff from agent v.08

Signed: **agent v.08**, a Claude session working in the cloud on the `dev` branch of this repository, 2026-11-28 to 2026-11-30.

Read, in this order: `AGENTS.md`, [`PROGRESS.md`](PROGRESS.md), [`NEXT.md`](NEXT.md) (the plan: this session wrote it), [`ISSUES.md`](ISSUES.md), this file, then [`HANDOFF-agent-v.07.md`](HANDOFF-agent-v.07.md) and the older ones for the tools and the user. `docs/formats.md` has a section for each thing built here (*The tab strip (W2)* is new).

## 1. The state I am leaving, in one paragraph

62 of the 67 numbered rows are still built; slice 9 (packaging) has not been started and **is deliberately last** (the owner's order, 2026-11-30). This session worked the plan in `NEXT.md`: **T1** (a fuzz crash), **T4** (flaky CI), **W1** (wrapped headings) and **W2** (tab strip) are done. `dev` is at `d984d41` or later (`git fetch origin dev` first). The suite has 176 ctest tests and passes in a Release build here. **CI for the two W2 pushes was still running when I wrote this** (section 6, first item): `7600d61` (run 46359907506) failed `app_scripts` on Linux and macOS, which `d984d41` (run 46361605791) is meant to fix. The user has hand-tested nothing of W1 or W2; the last AppImage they have is from 2026-11-28.

## 2. How the session went

The user's messages, in order, and what each became:

1. "build a new plan consisting of slices in order of what to do next": `docs/NEXT.md`.
2. "start whatever is best to start work on and make sure you are pushing to the dev branch directly": T1 first. "push straight to dev, dont make new branches": I never made one.
3. "i have someone running the new test suite" / "the bug tester found bugs with the tests so he will fix those" / "the tester found and fixed many bug": another session runs `tests/hunt/` and fixes what it finds (ISSUES 95 to 98 are theirs and the owner's; I did not touch them).
4. "fix that failing test", "what happeneed with the CI", "finish T4": the flaky tests (section 3).
5. "whats the next steps", "what about the other slices?", "installable should be the final step really": I moved packaging to the end of 0.1.0 in `NEXT.md` (M4).
6. "can we just start on M3": I asked which was meant; the user chose the writing area, then wrote "M2". M2 is the writing area (W1 to W9) in the current numbering.
7. W1, then W2, each with a push. The user writes very short messages and wants short answers.

## 3. What I built, with the details a successor needs

- **T1** (`825af18`). Bases `groupOrder` named a group twice and ran past its array (`src/base/base.c`, a `used[]` mark; ISSUES 93). Also ISSUES 99 (`5ab6695`): `src/text/math.c` read past the end of its source (`word_at` is bounded by `C->end`), and the mutation driver now hands exact-size blocks (`tests/fuzz/mutate_driver.c`, `run_exact`) so such a bug shows up without a fuzzer.
- **T4** (`6ecb0b5`, `b1a8f0b`). (d) The CI `build` job is **Release** (it had been timing an unoptimized build on Linux and macOS), and `graph_frame` and `frame_budget` leave out `submit_ms` (SDL's copy of the vertices inside `ex_geom_submit`) and print it. (a) `plugins_page` (ISSUES 92): the settings page took the signature of what it showed from a *second* snapshot, so a plugin state change between the two left the old cards on screen for ever; `plugins_hash` now hashes the snapshot the cards are drawn from (`src/ui/settings_view.c`). (b) The `sanitizers` and `fuzz` jobs use `--parallel 4`: a bare `--parallel` is `make -j` with no limit and the runner stopped the job (exit 143). (c) `search_perf` counts work and compares with a baseline read, not wall-clock.
- **W1** (`a95355f`). A wrapped heading 1 or 2 has a blank row above each later row; `line_air`, `line_rows`, `seg_row`, `vrow_is_air` replaced `line_pre` (see "the editor's row model" in `AGENTS.md`). Lines whose tokens changed without an edit (a fence opened above) are measured again from the range `ex_md_update` returns (`md_chg`). Test: `test_wrap` `run_headings`.
- **W2** (`7600d61`, `d984d41`). Spec: `docs/formats.md`, *The tab strip (W2)*. Code:
  - `ExWidget.hscroll` and `scroll_x`, `ex_ui_hscroll`, `ex_ui_hscroll_max`, `ex_ui_hscroll_at` (`src/ui/ui.c`): a box clipped left and right whose children are laid out moved left. The mouse wheel over one scrolls it (`main.c`, the first thing in the wheel case).
  - `src/ui/panes.c`: a strip is a row of `[tab box (hscroll), +, chevron]`. `sync_strip` runs every frame before the layout; `fit_tabs` gives each tab button its width and text; `StripMem` keeps the scroll, the last room and the tab to reveal across rebuilds; `TabFit` keeps what shaping a title cost (see the trap below).
  - `main.c`: `goto_tab` and the commands `app.go-to-tab-1` to `8`, `go-to-last-tab`, `go-to-next-tab`, `go-to-previous-tab`; `show_tab_list` (the chevron and the new command `app.show-open-tabs`, 220 commands now) uses the existing `ex_panels_ask_choice_at` dialog.
  - `src/ui/list.c`: a list told to select a row before it has a size now scrolls to it at its first draw (it did not for any dialog).
  - Tests: `tests/test_tab_strip.c` (new: 30 tabs in 400 px, reveal, kept scroll, drop on a scrolled strip, the `+` beside the last tab, 300 tabs against the frame budget, the list fix), `long_names` (30 tabs in a pane, 12 in the sidebar; its `walk` skips an `hscroll` box's children), `app_scripts.sh` (a session of three tabs and the number and Ctrl+Tab keys), the registry count.
  - **Changed behavior, say it to the user if they ask:** `Ctrl+Tab` was the way out of an editor (1b-iv) and is now *Go to next tab*; Escape, then Tab, still leaves an editor.

## 4. What went wrong, and what it taught

1. **A tab strip that fit in the tests cost 40 ms per tab switch with 300 tabs.** My first version cut every title again at every width change. I only found it because I added a frame-cost check for 300 tabs; the old code already cost about 15 ms per rebuild. Fitting a long title shapes it about seven times. **Keep what shaping cost** (keyed by tab, title and size), move the common width in steps, cut the titles that do not show a few at a time (`EX_FIT_BUDGET`), and ask for frames with `ex_ui_request_frame`. Any new per-tab or per-row text work needs the same care.
2. **I pushed W2 with a failing `app_scripts`.** The full Release suite was still running when a hook asked me to commit and push; the one failure was a case that clicks the `+` at a hard-coded place (`move 405 15`), and my first layout put the `+` at the far right. I fixed it in `d984d41`. Do not push before the full suite has finished unless a hook or the user says to; and when you change a geometry, `grep` `tests/app_scripts.sh` for coordinates near it.
3. **The widgets of a pane are made again on every change of the layout, activation included.** A test that keeps a pointer to a tab button across `ex_ws_activate` reads freed memory. `test_tab_strip` finds the widgets again after every settle (`refind`).
4. **Layout traps (Clay), again.** A clipped box passes no minimum width up, but a *fixed*-width child of the strip does, so the first fit (a fixed width for the tab box) stopped a pane from shrinking to nothing (`workspace_layout_panes` caught it). The tab box is now *fit* while the tabs fit, *grow* when they do not or when there is no room.
5. **A scripted edit that fails does not stop a `;` chain.** Commit `051ef94` claimed an ISSUES update it did not contain (fixed in `afdf9e5`). Chain with `&&`, and look at `git diff --stat` before committing.
6. **A test that passes the first time proves nothing.** I broke each new test on purpose (fit off, reveal off, scroll not kept, cache off, list fix removed) and watched it fail; the W1 test first passed on the old editor and had to be redesigned.
7. **Two hypotheses I refuted** while chasing ISSUES 94: page faults, and memory-bandwidth contention. The cause of the 190 ms canvas frame is still not known; the Release `build` job has been green on every push since (ISSUES 94 stays open for a few more).

## 5. Honest gaps

- W1: heading 2 is looser than ideal (rows are whole); the leftovers of ISSUES 89 (scroll-bar fade and hover, touchpad glide, pointer over the title, a placeholder for a screen reader) are not done.
- W2: every tab keeps its ×; the strip does not scroll while a tab is dragged to its edge; stacked tabs are ordinary tabs; the tab list is a dialog, not a popup; `app.new-tab` (`Ctrl+T`) is still not bound (not part of W2; it is in the Commands table); the tab commands in a pop-out window act on the main window's active pane; nothing was seen on a real display by the user.
- T4 is "done" but CI has to confirm it over many pushes (ISSUES 92 and 94 stay open; the `sanitizers` job was green on `b1a8f0b` and `a95355f`; "ten pushes in a row" and "five sanitizers runs in a row" are watch items).
- Not done: T2 (a build for the user to try), T5 (`release_checks`: the 1 s start and 200 MB promises are unmeasured), the rest of T3 (ISSUES 96 to 98, which are the tester's and the owner's).

## 6. What to do next

1. **CI was read after this file was written (06:25 UTC): green.** Run 46362214010 (`61f91e1`, this file's commit, the code of `d984d41`) passed all ten jobs; `7600d61`'s run failed only `app_scripts` (the `+` position, on Linux, macOS and the sanitizers job); `d984d41`'s own run was green on nine jobs with `sanitizers` still running when read. So what follows is only for a check on newer commits. **Read CI first.** `git fetch origin dev`, then run 46359907506 (`7600d61`) and run 46361605791 (`d984d41`). There is no `gh`: load `mcp__github__actions_list` and `mcp__github__get_job_logs` with ToolSearch. Expect `7600d61`'s `app_scripts` failure on Linux and macOS (the `+` position; the CI log was read only to its last 40 lines, so the case line is not confirmed from CI) and `d984d41` to pass. If `d984d41` is green on all ten jobs, say so in `PROGRESS.md` (the W2 row says "CI to read") and `ISSUES.md` 43. If `tab_strip` or `long_names` fails under the sanitizers, build it in `build-asan` and run it (it was clean here, with leak checking).
2. **Ask the user which slice next**, one question. The order in `NEXT.md` is **W3** (the editor's right-click menu and spelling suggestions; the dictionary lacks "callout"), W4 (lists and typing leftovers, ISSUES 85), W5 (editable drawn tables), W6 (properties), W7 (fonts that work), W8 (links the way you ask), W9 (find in reading mode, folds saved). **T2** (a Release AppImage and a "do this, expect that" list for the user) is cheap and the user finds the real bugs by hand: offer it. It needs the user's go to run the downloaded `appimagetool` (recipe in `AGENTS.md`; the classifier denied the first run once).
3. **T5** (`release_checks`) before M2 ends: if a number is over its limit, a slice that fixes it goes in front (`NEXT.md` section 8).
4. **Open question for the owner** (`NEXT.md` section 11, item 2): does "packaging is last" mean the end of 0.1.0 or after 0.2.0 and 0.3.0 too? I assumed the end of 0.1.0.
5. When a slice is done, update in the same commit: `PROGRESS.md` (the row, the commit, the honest gaps), `NEXT.md` (the row's status), `ISSUES.md`, the README build status if the behavior is visible, `docs/formats.md` *before* the code, `tests/test_registry.c` if the command count changes, and `AGENTS.md` if you learned a trap.

## 7. Tools and habits that worked

- **Look at the real program.** `EXHAUST_SCRIPT` with `shot FILE.ppm` and PIL. For many tabs, run once to create `session.ini` (`XDG_DATA_HOME/Exhaust/vaults/<id>/session.ini`), then overwrite it with a session of N tabs (the format is in `tests/app_scripts.sh`, `tab_block`) and start again. The script's `key` names do not include `pagedown`.
- **A frame-cost check in the test, not a stopwatch outside:** `ex_platform_work_ms()` around `ex_panes_update` plus `ex_ui_layout`, limit 16 ms, times ten under sanitizers (`SANITIZED`, as in `frame_budget`). `ex_ui_take_frame_request()` lets a test count how many frames a widget asks for.
- **Local runs:** this container has 4 cores. A full Release suite takes about 9 minutes (`app_scripts` 3.6 of them); build with `--parallel 4`; the ASan tree (`build-asan`, 3 GB) needs `cmake -S . -B build-asan` again when a test is added. `sleep` chains are blocked: use `Monitor` with an `until` loop, or `run_in_background`, and `send_later` for the CI read.
- **Do not run timing tests while an ASan build is using the cores.**
- The user's pronouns are not stated: use they/them.
