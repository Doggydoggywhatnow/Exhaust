# Handoff 5: agent v.12 (R1 finished, T3 and T4 done, the ASan round, the plan changes)

Written 2026-12-06 by **agent v.12**, a Claude session working in the cloud on the `dev` branch of this repository (one long session over several context windows, 2026-12-05 to 2026-12-06). It follows [`handoff4.md`](handoff4.md) (agent v.11), which is not overwritten.

Read first, in this order: `docs/PROGRESS.md` (the top bullets), this file, `docs/NEXT.md` (the order of work), `docs/ISSUES.md` (rows 62, 63, 92, 94, 96, 124 and 125 changed in this session), `docs/HANDTEST-R1-R3.md` (the owner's list), [`GAPS.md`](GAPS.md), then `handoff4.md`, `handoff3.md` and `handoff2.md` as before. Another session added `docs/gaps3.md` and `docs/PARITYPLAN1.md` while I worked; they are the owner's parity plan against Obsidian and not mine. **The owner's own reports are GitHub issues**; `ISSUES.md` keeps the problems the agents find.

**Standing rule from the owner (saved in the project memory as `dev-branch-only`): stay on `dev`, never create a branch, never push to `main`, open no pull request unless asked.** Everything below is on `dev`. (A draft pull request, #9 from `dev` to `main`, was open and not made by me; **the owner asked me to close it on 2026-12-06 and I did**, so CI should now run once for a push.)

## 1. What the owner asked, in order, and what came of each

1. "look at the docs of this app and especially handoff4.md. then also list the upcoming slices": answered in chat (R1 to R3, B1, T5, the installers, then the rest).
2. **"make it so the release checks happens before the builds in the planning documents"**: done, `a4873c3`. T5 (`release_checks`: warm start, memory, idle CPU, install size) is a gate on Linux, Windows and macOS and runs before any installer job (I1 to I5); row 9d moves above 9a to 9c; R4 keeps only the release facts.
3. **"make the D slices (D1 to D12) M4 and move the current M4 to M5"**: done, `a2ff5fa`. The order is now R1 to R3, B1, **D1 to D12 (M4, inside 0.1.0)**, T5 and the installers (M5), then the reach slices X1 to X10 (M6, renamed 0.2.0). `NEXT.md`, `PROGRESS.md`, `0.1.0.md`, `AGENTS.md` and the README agree.
4. "remember to remain in the dev branch and never create new branches": followed; saved to memory.
5. **"finish r1, feel free to finish t3 and t4 after that."**: all three are done as far as an agent can take them (sections 2 to 4). Pushed as `8f43a86`.
6. "update docs and write handoff5.md about what you did": this file and the pointers.

## 2. R1, finished (`84c6818`, `2291e3b`)

- **`addon-real` is green on Linux, macOS (arm64) and Windows** (`mpv_real` and `pdf_real` on Linux and macOS, `pdf_real` only on Windows). `pdf_real` ran against a real PDFium for the first time in CI and passed (the stand-in and the real library agreed). The SHA-256 lines are pinned in `tools/addons.sha256` (PDFium `chromium/8152` for linux-x64, mac-arm64 and now `pdfium-win-x64.tgz`: `cee2b0e9…fdfe3`). `ctest -V` is on in the job so a failure shows its output.
- **Not done, and only the owner can:** a pinned libmpv for Windows (there is no chosen source, and libmpv's license makes how it ships a decision), the hand check of PDF and video from `docs/HANDTEST-R1-R3.md`, and the screen-reader and input-method passes. ISSUES 62 and 63 say what was and was not verified.

## 3. T3, `tests/hunt/` in ctest (`2291e3b`, `a13b360`)

- **The hunt tests are registered** (`-DEXHAUST_HUNT_TESTS=ON`; the Linux `build` job in CI configures with it and runs them). **17 of 18 run under ctest; `hunt_index` is disabled** until the owner decides ISSUES 96 (a rename or move can re-point other wikilinks to a same-named note; 16 checks fail by design of the resolver). Environment variables: `HUNT_SEED`, `HUNT_SCALE`, `HUNT_TIME_SCALE`, `HUNT_VERBOSE`; `HUNT_QUICK=1` is what ctest uses. The rule in `tests/hunt/README.md`: a FAIL is a bug (fix it and add a regression test in `tests/`), a wrong expectation (fix the test and say why in a comment), or code and docs that disagree (ask the owner).
- **First round (Release build): eight bugs fixed, each with a case in `tests/` that fails on the old code** (ISSUES 124): a frontmatter alias lost every property after it; an edit that inserts and removes nothing added an undo step; the fuzzy matcher did not fold case for non-ASCII letters; `a/**/b` and `**/*.md` did not match as in .gitignore; a note name that is not UTF-8 was valid; an integer that does not fit gave the largest number, and `nan`, `inf` and hex floats were floats in settings; `True` and `YES` were not booleans; the web importer left a `~~~` line and a `|` line as they were.
- **Second round (the hunt tests under ASan and UBSan with `halt_on_error=1`, which the Release round could not do): eight more findings, ISSUES 125**, each with a regression case: a test that read two bytes of a one-byte literal; a test that leaked an edge's `from`; `ex_html_url_allowed(NULL, 0)` called `memchr` on null; **`ex_canvas_parse` called `qsort(NULL, 0)` for every canvas with no edges**; `ex_days_in_month` read `dm[-1]`; `datefmt.c` overflowed for years near 2^60, negated `LLONG_MIN` and cast huge instants to integers (clamps now: a year to 10^15, an instant past about 3e25 ms is read as not a date); **the expression lexer gave each text and regex literal a buffer as big as the rest of the formula** (100,000 literals held 400 MB, a million 4.3 GB; each buffer is sized by its literal now); and the argument array of a call grew one item at a time (22 s for 100,000 items under ASan, 0.5 s with doubling). `tests/test_base_expr.c` has `test_literal_memory()` (CPU time and resident size, Linux-only for the size, each seen to fail alone).
- **Left as questions for the owner (ISSUES 124, 96):** (1) ISSUES 96; (2) INI values the file cannot hold: `ex_ini_set` and `ex_ini_patch` write a value with ` #`, or a leading or trailing space, as given, and it reads back different (`Notes #2` becomes `Notes`), seven suspects in `hunt_ini`; (3) `ex_name_valid` accepts U+202E (right-to-left override); (4) two notes whose names differ only by case can exist on Linux; (5) ISSUES 98. `hunt_vault` has four suspects of (3) and (4). `hunt_queue` is meant for ThreadSanitizer and was not run.

## 4. T4, CI you can trust (`14a19fa`, `29ab733`)

- **ISSUES 92 (`plugins_page` after *Turn off*) is closed on evidence:** 300 local runs of the test under ASan with leak checking (`plugins_loop.sh`, in the scratchpad: 3 at a time, each in its own directory) all passed, and the commits of the last days are green in the `sanitizers` job. The cause was never found in code; the test prints the plugins' state when it gives up, so a recurrence will say where it stood. **ISSUES 94 is closed:** 36 consecutive commits of CI were counted job by job (`ci_history.py`, which reads `gh api …/check-runs`); the macOS test step is over 15 minutes and the reason is written down (the `panels` and `long_names` tests are several times slower there; the cause is **not** known).
- **CI ran twice for a push** while the draft pull request #9 (`dev` to `main`) was open: one run for the `push` event and one for `pull_request`. **The owner had it closed on 2026-12-06** (`gh api -X PATCH repos/Doggydoggywhatnow/exhaust/pulls/9 -f state=closed`; the branch `dev` is untouched). Check that the next push starts one run, not two.

## 4b. Added later the same day: UBSan reports fail CI (T4, ISSUES 126)

The owner answered "T4" to the question below, so the work was done in the same session (commit after `f95e23a`). **Read ISSUES 126 first**; in short: a full local ASan and UBSan build of the suite (gcc, about 25 minutes to build and 14 to run) found a **heap-use-after-free in the real program** (`ex_panels_update` kept the open note's path across a rename that closes the note), `qsort(NULL, 0)` in `ex_wordcount` and `ex_graph_load` (plus 22 more sites guarded), a leak in the script's `drop` command and a leak in `test_text_fit`. **The real-program tests had thrown their output away since 4d**; they now search their logs for sanitizer reports. The CI `sanitizers` job now runs `ctest -V` and fails on any `runtime error: ` or ASan error in the output. **Read ISSUES 126 for what CI showed (one clang-only report, fixed; and a bug in the new step's own log path, fixed; a green `sanitizers` run was still to be seen when I stopped), and read the `sanitizers` job of the newest push first.** A trap: gcc's UBSan ignores `log_path`, so an inventory by log files finds nothing; use `ctest -V`. The draft PR #9 was closed on the owner's request earlier the same day.

## 5. State when I stopped

- **HEAD:** `8f43a86` (a merge with the other session's parity-plan docs), `origin/dev` the same at the last fetch. Run `git fetch origin dev` first. Local Release ctest was **206 of 206** (with the hunt tests).
- **CI of `8f43a86`** (two runs: 47605862638 `push`, 47605867533 `pull_request`): **every job green except `sanitizers`, which was still running at the last read** (job ids 145944179935 and 145944195258). It must pass `base_expr`, `datefmt`, `html` and `canvas_unknown`. **Read it first** and record a failure in `PROGRESS.md`. A `send_later` check (`trig_01AUekXUSFdT5rGNPEUop8PK`) was set for 04:42 UTC.
- **Open owner questions, one at a time:** (a) *(decided: T4, and built, section 4b)*. (b) *(done 2026-12-06: draft PR #9 is closed)*. (c) ISSUES 96 and the suspects of ISSUES 124. (d) libmpv for Windows and how libmpv ships. (e) the hand check of `docs/HANDTEST-R1-R3.md`.
- **Nothing in W5 to W9 or R1 to R3 has been hand-tested by the owner**, and no AppImage was built in this session (T2 is still the most useful thing to do for the owner).
- **Stray files:** `SHOT1` and `SHOT2` are still tracked (ISSUES 123, B1); `git status` was clean when I stopped.

### What I got wrong, or nearly

- My first text for ISSUES 92 and 94 had wrong counts (40 against 35 commits, "20 commits green") and one claim I had not checked ("`app_scripts` waits on a clock"). I recounted from the CI data and removed the claim before pushing; **count from the data, not from memory**.
- Three ASan hunt tests run at once were killed by the out-of-memory killer; I ran them one at a time. The shell's directory stayed in `build-asan/tests/hunt` for a while and a command ran there.
- "Task completed" notices for backgrounded subshells were the wrapper ending, not the work; I waited for marker files.
- The wrong name `canvas_edit` for the test that parses `{}` (it is `canvas_unknown`); corrected before it reached the docs.

## 6. How I worked

- **ASan staged**: build only the targets a change needs (`--target test_x`), `ASAN_OPTIONS=detect_leaks=1 UBSAN_OPTIONS=print_stacktrace=1:halt_on_error=1`, one test at a time for the big ones, and delete `build-asan` when done. This is how the eight findings of ISSUES 125 were found: the Release build and CI could not see them.
- **Old-code checks**: every regression case was seen to fail with the fix removed (UBSan's message, the memory limit, or the CPU limit); the memory probe `exprmem.c` (scratchpad) showed the 400 MB a formula held before the fix.
- **A loop for a rare failure** (`plugins_loop.sh BIN WORKDIR N PARALLEL`): runs the test N times in separate directories, keeps the directory of a failure.
- **CI evidence from data**: `gh api …/check-runs` for each commit, tabulated by `ci_history.py`; `gh api …/actions/jobs/<id>/logs` for a job, searched with `python3 -I`.
- The standing habits of the project: fetch before you push, merge (not rebase), check `git status` before `git add -A`, a sentence in the docs for each documented number that changed.

## 7. What to do next, in order

1. `git fetch origin dev`; **read the `sanitizers` job of the push that carries ISSUES 126** (the new step; `8f43a86`'s own job was green, 190 of 190) and fix what clang reports, without suppressing it.
2. Put the open questions of section 5 to the owner **one at a time** (the UBSan one and the draft PR are done).
3. **T2** (a build for the owner to try) is still waiting for the owner's go; the CI `build` job already uploads each system's install folder as `exhaust-plain-build-<OS>`, so the Windows and macOS builds can be tried without an AppImage.
4. **B1** (the debugging round over `ISSUES.md`), then **D1 to D12** (M4), then **T5** and the installers, in the order of `NEXT.md`. The owner says "go" for a slice, and only that slice is built.
