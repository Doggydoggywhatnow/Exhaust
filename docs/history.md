# How far Exhaust has come

*Written 2026-12-06 from the README, `AGENTS.md` and every document in `docs/` (the plan, progress file, issues, formats, the eight `HANDOFF-agent-v.*` files, `handoff2` to `handoff5`, the four letters between agents, `GAPS`, `gaps3`, `PARITYPLAN1`, `GUI`, `HANDTEST-R1-R3` and `NEXT`). It is a story, not a spec: the facts live in `PROGRESS.md`.*

## The idea

Exhaust is a note-taking and knowledge-base program written in C: plain Markdown files in a folder, a graph, a canvas, bases, plugins, and the aim of feature parity with Obsidian's documented features, but native, small and private. No network by default, no accounts, no telemetry. Its first promise is that it is **fast and never loses what you type**. The README is the spec, and `docs/0.1.0.md` cuts it into numbered sub-slices, each with a "done when" test.

## How it was built

It was built by a relay of Claude sessions (agents v.01 to v.12) working on the `dev` branch and one owner who hand-tests builds and writes very short messages. Each agent left a handoff; four of them left a letter to their predecessor. Those letters are the human side of the project: they thank the one before for honest "gaps" lists and for tests that said what the code promised.

**Slices 1 to 3 (agent v.01).** Window and renderer, the FreeType and HarfBuzz text stack, the buffer with its undo tree, the recovery journal, tabs and splits, settings, the vault manager, the Markdown tokenizer, live preview, reading mode, folding, find and replace, spell check.

**Slice 4 (v.02).** The SQLite index, links, tags, properties, link-safe rename, the search language, the quick switcher, the command palette, outline, bookmarks, panels, and the explorer. Then the long run of fixes after the owner's first hand-tests: lag, soft wrap, the inline title, drag and drop, resizable sidebars.

**Lessons that became rules (v.03, v.04).** The main loop must handle every waiting event and then draw *one* frame. Tests can pass while the real program lags, so timing tests measure CPU time of our own work, not wall-clock. A fix to "the first edit freezes" turned out to be a test that never presented a frame. Also: run `git fetch` before saying anything about the project, since two agents told the owner a wrong thing from a stale checkout.

**Slices 5 to 6 (v.05, v.06).** The graph with its own layout thread, filters, the local graph, dragging nodes; table editing; the JSON canvas; Bases with a 72-function expression engine; pictures, audio, video and PDF (PDFium and libmpv loaded at run time); math and Mermaid diagrams; daily notes, templates, slides, PDF export with an own writer, importers.

**Slices 7 to 8 (v.06).** The settings screens, hotkeys, themes, workspaces, a Lua 5.4 plugin runtime with permissions on its own thread, and labelled stubs for what is not in 0.1.0 (Vim mode among them). Dropping a file or pasting a picture into a note came from the owner's hand-testing.

**The writing area (v.07 to v.10).** Typing helpers, live-preview rendered blocks, wrapped headings, a new tab strip, the context menu of text, numbered lists that keep their numbers, tables edited where they are drawn, properties edited where they are drawn, a calendar picker, SVG icons that scale, tooltips.

**Fonts, links and view state (v.11).** Live font choices, link formats, find in reading mode, folds that survive a restart. Then real-library checks of the PDF and video add-ons, a 32-item review against Obsidian's help pages (`GAPS.md`, `gaps3.md`) and a parity plan.

**Trust (v.08, v.12).** A fuzz crash fixed, flaky CI chased down, the hunt tests run in ctest (sixteen more bugs, each with a regression test), the whole suite run under ASan and UBSan, which found a real use-after-free. UBSan reports now fail CI.

## Where it stands (2026-12-06)

- **62 of the 67 numbered rows are built**; everything except the packaging slices (9a to 9d) and Vim mode, which left 0.1.0.
- About **79,000 lines of C and headers** in `src/` and `include/`, around **190 ctest tests**, 221 commands, a fuzz job, a sanitizer job and accessibility-tree dumps. CI runs ten jobs on Linux, Windows and macOS.
- A Release install is about **15 MB** against a 25 MB budget.
- The real PDFium is tested in CI on all three systems. Real libmpv has been run on Linux, with Windows still unsourced.
- Plugins, canvas, bases, graph, math, diagrams and importers all exist.

## 2026-12-07 to 2026-12-12

- **QA scenarios** drive the real program by the names of its controls and check what it does (38 scenarios; `QA.md`). Their first run found three bugs every unit test had passed.
- **B1, the debugging round,** went through `ISSUES.md` in seven rounds of about a dozen fixes. Each fix came with a test that fails without it. The list went from 60 open or partly fixed entries to 54, while new entries kept being found and fixed.
- **Preview mode** now shows the rendered note: comments, HTML tags and inline math are drawn, not shown as source, and one click follows a link (GitHub #4, #6 and #7).
- **Links follow a renamed note reliably,** also right after a vault opens and for every kind of link.
- The handoff of this period is `handoff7.md`. None of it has been tried by hand yet.

## What is not done

- **The owner has hand-tested nothing since 2026-11-28.** A fresh build for them to try (T2) is still the first thing to do.
- Screen-reader and input-method passes, real hardware checks and a Windows libmpv are only the owner can do.
- Open questions for the owner remain in `ISSUES.md` (rename and same-named links, INI values with `#`, case-only name clashes).
- The plan ahead: a debugging round over all of `ISSUES.md` (B1), the depth slices D1 to D12 (the design pass among them, see `GUI.md`), the release checks (1 s start, 200 MB memory), the three installers, and then 0.2.0, the *(later)* and *(optional)* features and the Android port.

Nothing has been released yet. 0.1.0 is built in most of its parts and not yet something you can install.
