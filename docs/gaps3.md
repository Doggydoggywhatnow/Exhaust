# Exhaust against Obsidian's help pages: gaps, third pass (`gaps3.md`)

**Date:** 2026-12-05. **Code read:** `dev` at `84c6818` ("R1: pin the two PDFium checksums…").
**Input:** `obsidian-help-pages.zip`, **all 179 pages read** (17 folders: Home, Getting started, Editing and formatting, Linking notes and creating graph, Files and folders, User interface, Plugins, Bases, Import notes, Extending Obsidian, Obsidian CLI, Web Clipper, Help and support, Obsidian (mobile, early access, credits), Contributing, Obsidian Sync, Obsidian Publish, Teams, Licenses and payment).
**Companion to** `docs/GAPS.md` (G1 to G32). That file said it had read about 50 pages in full; this one reads the rest. IDs here are **N1…** so they never collide with G-numbers; where a finding corrects or extends a G, it says so.

## How each claim was checked

Every row below carries one of three marks, because a gap list that guesses is worse than none.

- **[run]**: I built a Release binary of `dev` and drove it with `EXHAUST_SCRIPT` (the way `AGENTS.md` describes), and looked at the screenshots.
- **[code]**: searched the sources or `docs/formats.md` (a `grep` for the name, or reading the function). Not run.
- **[docs]**: only the help page says it, and only the README, spec or plan say what Exhaust does. Not checked in code.

Not verified: anything on Windows or macOS (there is no such machine here); behaviour of PDFium and libmpv (the add-on libraries are not installed here).

## Out of scope (not gaps)

Listed so nobody has to ask again. They are Exhaust's **Non-goals** or its stated future goals, not omissions.

| Obsidian feature | Pages | Why it is out |
|---|---|---|
| Sync (E2E, version history, selective sync, sync log, conflict files, profiles) | 15 | Non-goal. Exhaust relies on the user's own sync tool (see N17 for the two parts that do touch Exhaust) |
| Publish (the `publish`, `permalink`, `description`, `image`, `cover` properties, `publish.css/js`, domains) | 16 | Non-goal. The properties are ordinary properties: Exhaust must keep them untouched, which the "never reformat YAML" rule already does |
| Teams, licenses, payment, accounts, 2FA, Catalyst, early access | ~12 | Accounts and payment are non-goals |
| Web viewer, embedded web pages (`<iframe>`, YouTube, tweets), "web page" canvas cards, web viewer bookmarks | ~4 | Non-goal: no browser in Exhaust |
| JS community plugins, the community directory and its scorecards, community themes | ~8 | Exhaust uses Lua; its own themes are plain files |
| iOS and Android pages: widgets, Quick Capture, Voice Capture, Share Sheet, Siri, Spotlight, Quick Settings tiles, vault storage | ~12 | Mobile is only a future Android goal |
| Contributing and style guide | 4 | Documentation for Obsidian's own docs. (JSON Canvas is shared: Exhaust's canvas already uses it) |
| Maps (Bases layout) | 1 | A community plugin that fetches tiles from the network. Would be `*(optional)*` at most |

Calibration used for the rest: Importer and Maps are community plugins, the Web Clipper is a separate browser extension, and Obsidian's CLI needs the running app.

## Summary table

Kinds as in `GAPS.md`: **Parity** (Obsidian has it, Exhaust does not), **Depth** (both have it, Exhaust's is shallower), **Confidence** (built but not shown to work), **Structural** (a decision, not a feature). Sizes: S under a day, M a few days, L a slice or more. "Planned in" uses the slice names of `NEXT.md`.

| ID | Gap | Kind | Size | Planned in | Checked |
|---|---|---|---|---|---|
| **N1** | **67 of the 221 declared commands are not bound: their default shortcut does nothing** | Confidence | M | not planned (the plan says "left alone") | run + code |
| N2 | Tab right-click menu and tab pinning have no UI | Parity | S | not planned | code |
| N3 | Highlight colours: six commands exist, none is bound | Parity | S | not planned | code (corrects G13) |
| N4 | `[[##` and `[[^^` (vault-wide heading and block search) are missing | Parity | S | not planned | code |
| N5 | No *Show debug info*, no startup-time report, no "notify when startup is slow" | Parity | S | not planned | code |
| N6 | Bases: Sort, Group, Filter and Properties menus, search, drag to reorder and cell editing are missing (Results limit, copy and CSV export are built) | Depth | M | D-slices (check) | docs |
| N7 | PDF viewer: page layouts, search options, copy as quote, link to selection | Depth | M | R1 follow-up | docs |
| N8 | Importers: 5 formats built (Markdown, plain text, HTML, CSV, Textbundle); 12 are disabled *(later)* entries | Parity | L | D9 / X-slices | code |
| N9 | Importer *templates* (Knap `{{var|filter}}` and `{% if %}`) | Parity | M | not planned | docs |
| N10 | CLI and URI are stubs (extends **G19**) | Parity | M to L | X1 | code |
| N11 | Web clipper is a stub (extends **G20**) | Parity | L | extras/clipper | code |
| N12 | Stacked tabs: stored and shown in the name, no drawing | Depth | S | not planned | code |
| N13 | Canvas export as image is declared, not bound | Parity | M | not planned | code |
| N14 | `exhaust://`-style *Copy URL for current file* has nothing to point at | Parity | S | with N10 | code |
| N15 | *Download attachments for current file* unbound | Parity | M | not planned | code |
| N16 | Per-property display (Visible, Hidden, Source) and `Format converter` | Depth | S | check | docs |
| N17 | Vault inside a third-party sync folder: no warning; no conflict-file naming rule | Confidence | S | D4 | docs |
| N18 | Filename validation across operating systems (Sync's illegal-name lists) | Depth | S | check | docs |
| N19 | Pop-out windows and "always on top" are declared, unbound | Parity | M | not planned | code |
| N20 | Window frame style, translucency, custom app icon, native menus | Depth | M | not planned | docs |

Two corrections to `GAPS.md`: **G13** said highlight colours were "not in the spec"; they are (N3). **"CJK word count unverified"**: it is built (`src/spell/words.c`). **"Make a copy"** exists in the explorer menu (`src/ui/fileactions.c`).

---

## N1. Sixty-seven declared commands do nothing (headline finding)

`docs/formats.md` lists 221 commands, each with an Obsidian-style default shortcut. A command runs only if `main.c` bound a function to it with `ex_commands_bind`; `src/settings/registry.c` (`available()`) treats a command with no function as unavailable. The hotkey path (`src/main.c`, `ex_hotkeys_find` then `ex_commands_available` then `ex_commands_run`) therefore ignores the shortcut. I compared every id in the table against every id bound in `main.c`: **154 are bound, 67 are not.**

**Verified in the running program [run]:** Ctrl+T (new tab) does nothing; Alt+Enter, Ctrl+; and Ctrl+Shift+T (reopen closed tab) also changed nothing, and the status bar stayed the same.

The 67, grouped:

- **Tabs and windows (about 30):** `app.new-tab`, `app.new-window`, `app.undo-close-tab`, `app.toggle-pin`, `app.toggle-stacked-tabs`, `app.close-all-other-tabs`, `app.close-others-in-tab-group`, `app.close-this-tab-group`, `app.close-window`, `app.split-right`, `app.split-down`, the four `app.focus-on-tab-group-*`, `app.focus-on-last-note`, `app.move-current-tab-to-new-window`, `app.open-current-tab-in-new-window`, `app.open-link-under-cursor-in-new-tab/-to-the-right/-in-new-window`, `app.create-new-note-in-current-tab`, `app.create-note-to-the-right`, `app.toggle-window-always-on-top`.
- **Files:** `app.delete-current-file`, `app.save-current-file`, `app.make-a-copy-of-the-current-file`, `app.open-file-from-outside-the-vault`, `app.open-in-default-app`, `app.show-in-system-explorer`, `app.show-trash`, `files.create-new-folder`, `files.reveal-current-file-in-navigation`, the three `copy-…path/url` commands.
- **Editor:** `app.follow-link-under-cursor`, `app.show-context-menu-under-cursor`, `app.increase-font-size`, `app.decrease-font-size`, `app.toggle-line-numbers`, `app.toggle-readable-line-length`, `app.toggle-fold-properties-in-current-file`, `app.toggle-default-mode-for-new-tabs`, `editor.rename-this-heading`, the six colour highlights (N3), `app.add-alias`, `app.add-file-property`, `app.clear-file-properties`.
- **App:** `app.open-help`, `app.show-debug-info` (N5), `app.manage-vaults`, `app.open-vault`, `app.toggle-light-dark-mode`, `app.toggle-ribbon`, `app.reload-app-without-saving`, `canvas.export-as-image` (N13), `app.download-attachments-for-current-file` (N15).
- **Sync stubs (4, correct to leave unbound):** `sync.*`.

Some of these have another route (the pane menu, the explorer menu, the settings page), so the *feature* may exist while the *shortcut* does not. That is the point: a user who learned Obsidian's shortcuts presses them and nothing happens, and the hotkeys screen lists them as if they worked. The spec text says unbound commands are "shown disabled, never hidden", so the screen is honest about it, but the palette and the hotkeys page then show 30% of the table greyed out.

**Why it matters.** Muscle memory is the first thing an Obsidian user tests. Ctrl+T, Ctrl+Shift+T, Ctrl+Alt+arrows and Ctrl+/- are the first ones tried.
**Size.** Most are one-line bindings to functions that already exist (tabs and splits are in `workspace.c`; `pane_menu` in `main.c:2510` already does several). Estimate M for all 67, S for the 15 most used.
**Suggestion.** One slice, "bind what exists": bind everything that already has a function, mark the rest as stubs in the table (`stubs_disabled` already walks stubs), and add a test that fails when a non-stub command has no binding.

## N2. No tab right-click menu, no way to pin a tab

Obsidian's tab menu: close, close others, pin, link with tab, move to new window, bookmark N tabs. In Exhaust `tab_mouse` (`src/ui/panes.c:160`) handles left and middle clicks only. The workspace can pin a tab (`ex_ws_set_pinned`, `src/workspace/workspace.c:639`, and the pane draws a pinned name), but **nothing calls `ex_ws_set_pinned`**: there is no command, no menu and no button. Pinned tabs, which Obsidian uses so that "links open elsewhere", cannot exist in practice. [code]

## N3. Highlight colours (corrects G13)

Obsidian 1.x adds six highlight colours (`==🔴 text==`-style swatches, a menu, `==` suggestions). `docs/formats.md` already declares `editor.toggle-{red,orange,yellow,green,blue,purple}-highlight`, and the theme has `colors.highlight`. None of the six is bound (N1), the single `editor.toggle-highlight` is. So the gap is smaller than G13 said: bind six commands and decide how a colour is stored (Obsidian writes a variant of the plain `==…==`; check the page before choosing, since the file format is frozen once released). [code]

## N4. `[[##` and `[[^^`

The linking pages describe typing `[[##` to search headings in the whole vault and `[[^^` for blocks in the whole vault. `[[#` and `[[#^` inside one note exist; the two vault-wide forms are not in `src/ui/panels.c` (`ex_panels_suggest_links`) or `formats.md`. [code]

## N5. Help and diagnostics

*Show debug info* (copy a report), the **startup time report** (total, init, vault load, workspace, core plugins) and "notify if startup takes longer than expected". Exhaust has the command id `app.show-debug-info` (unbound), no startup report, and the setting `[general] startup_notice` is a **stub**: its row (`src/ui/settings_rows.c` line 19) says "Not in this version" and nothing in `src/` reads it. This one is cheap and **fits Exhaust's own promises**: the AGENTS.md budget is a warm start under 1 second, but the user cannot see their own number. A startup breakdown and a debug-info copy (version, OS, vault size, plugins on) also help every bug report. [code]

## N6. Bases: toolbar and views

The expression engine matches Obsidian's function list (72 functions and the fuzz target). **Built (README, 6b-iii):** the view menu (add, rename, delete, switch), *Results* with a limit, copy as a Markdown table and CSV export, per-layout settings (row height, list markers and separator, card size and image property, kanban column width), *Edit source*, and a base block or embed in reading mode. **Missing, and the README says so ("Not built yet"):** the Sort, Group, Filter and Properties menus (Obsidian: *all / any / none* with nested groups and an advanced editor, multi-property sort, one group, a column's *Summarize* menu), a search box, drag to reorder views and columns, editing cells, manual group order, and YAML comments are lost on rewrite. This is `NEXT.md` D2. I did not run the Bases view for this pass. (An earlier version of this section listed *Results limit, copy and CSV export* as missing; they are built.) [code: README] 

## N7. PDF viewer depth

Obsidian's PDF page lists: sidebar thumbnails and table of contents, *Copy link to page N* on a thumbnail, fit width/height, single page, two-page odd/even, *adapt to theme*, search with match case / highlight all / diacritics / whole word, *Copy as quote*, *Copy link to selection* (`#page=1&selection=32,0,32,14`) and an embed toolbar with *Edit this block*. The 6d spec covers the viewer; I have no run of `pdf_real` (it has never run, per `handoff4.md`), so **this is confidence, not only depth**. [docs]

## N8. Importers: four of sixteen

`src/import/import.c:15` has a `LATER[]` list of twelve importers that are declared and not built (shown muted, as *(later)*). Obsidian's Importer plugin covers CSV, HTML, Markdown, Textbundle, Airtable, Apple Journal, Apple Notes, Bear, Craft, Evernote, Google Keep, Logseq, OneNote, Notion, Roam and Tomboy. Exhaust builds five (Markdown, plain text, HTML, CSV, Textbundle). Note the calibration above: in Obsidian this is a community plugin. For a new user *the import is the first thing they do*, so Evernote, Notion, Logseq and Roam are the ones to build. Evernote has two traps from the page: `Stack@@@Notebook` folders and tag hierarchy. [code]

## N9. Importer templates

Exhaust has importer templates already (the *Importer* settings page, `docs/formats.md` *Import*). Obsidian's use Knap ( `{{var|filter}}`, `{% if %}`, variables `body content ctime date importer folder mtime noteName path properties source sourceId time title`, preview of up to ten samples, load from a note, output folder, existing-notes policy). I did not compare Exhaust's template language with Knap's variable and filter list. This matters mostly with N11, because the web clipper uses the same language (about 70 filters). [docs]

## N10 and N11. CLI, URI, clipper (extends G19 and G20)

Both still stubs: README line 196 says so, and `allow_uri_callbacks` is a disabled row. What the pages add to `GAPS.md`:

- The **URI** page defines `open` (vault name or id, file or path, `paneType` tab/split/window, `#heading`, `#^block`), `new` (`name`, `file`, `path`, `content`, `clipboard`, `silent`, `append`, `prepend`, `heading`, `overwrite`, `x-success`), `daily`, `unique`, `search`, `choose-vault`, `hook-get-address` and the x-callback pair `x-success` / `x-error`. A shortened form `obsidian://vault/name/note` also exists.
- The **CLI** page lists about 110 commands in groups: files, daily, search, tags, tasks, properties, bases, plugins, themes, workspaces and `dev:*`. It requires the running app. Registration differs by system (Windows redirector `.com`, a macOS symlink in `/usr/local/bin`, `~/.local/bin` on Linux).
- The **Web Clipper** is a browser extension with templates as JSON, triggers (URL prefix, regex, schema.org), a highlighter, a reader view, and an LLM "interpreter" (network; would be `*(optional)*`).
- Linux desktop file registration (`%u`) and the clipper's Wayland-clipboard notes are the platform parts and belong in `src/platform/`.

Order: URI first (small, needed by everything), then the CLI over the same IPC, then the clipper. [code]

## N12 to N16, N19, N20: smaller items

- **N12 Stacked tabs.** The workspace stores `stacked` and the pane name says "(stacked)", but the strip never draws a stack and `app.toggle-stacked-tabs` is unbound. [code]
- **N13 Canvas export as image.** Obsidian: PNG of the viewport or the whole canvas, zoom, privacy mode. Exhaust's `canvas.export-as-image` is declared and unbound. I did not check whether a PNG writer is vendored. [code]
- **N14 *Copy URL for current file*** needs N10. [code]
- **N15 *Download attachments for current file*** (the clipper leaves external image links; this command downloads them). Network: `*(optional)*` if built. [code]
- **N16 Properties.** **Corrected after reading the code:** `[editor] properties_in_document` is `visible|hidden|source` (so the display choice exists, per note) and the *Format converter* is built and bound (`format-converter.frontmatter-migration`, `tests/test_format_converter.c`). Not checked: whether it covers all three of `alias`, `tag`, `cssclass`; whether a date property links to the daily note in live preview; JSON-style values. [code]
- **N19 Pop-out windows.** `app.open-current-tab-in-new-window`, `app.move-current-tab-to-new-window`, `app.new-window`, `app.close-window` are declared; I did not check what window code could be reused. [code]
- **N20 Appearance.** Window frame style (own / native / hidden), translucency, custom app icon, native menus, hardware-acceleration toggle. Mostly platform code in `src/platform/`; none is in the settings table. [docs]

## N17 and N18. Living in a synced folder

Obsidian's Sync pages are out of scope, but two things in them are about *any* vault:

1. **Warning when the vault sits in a third-party sync folder** (Sync shows a red error). Exhaust's rules put the index in the OS cache folder because "a SQLite file in a synced folder corrupts"; the user still gets no warning if they move the *vault* into Dropbox. `D4` in `NEXT.md` covers living in a synced folder; the warning and the conflict-file naming (`name (Conflicted copy DEVICE YYYYMMDDHHMM).md`, which Syncthing, Dropbox and Obsidian Sync all produce) should be in it: Exhaust should recognise such files and offer to merge, not index them as ordinary notes. [docs]
2. **Illegal filename lists** across operating systems: a note created on Linux with a name Windows cannot hold breaks the sync. Exhaust already forbids `# ^ [ ] |` and reserved Windows names; the page also lists trailing dots and spaces, and length limits. [docs]

---

## Coverage by folder (what was read, what came out of it)

| Folder | Pages | Result |
|---|---|---|
| Editing and formatting | 14 | N3, N4, N16; callouts, tables, math, footnotes, comments, folding, multiple cursors, find and replace all present in the spec (not re-verified line by line) |
| Linking notes, graph | 4 | N4 |
| Files and folders | 6 | N17, N18; trash settings, relocation of attachments present |
| User interface | 12 | N1, N2, N12, N19, N20 |
| Plugins | 28 | N3, N13; every core plugin has a slice: Audio recorder, Backlinks, Bookmarks, Canvas, Command palette, Daily notes, File explorer, File recovery, Footnotes, Format converter, Graph, Note composer, Outgoing links, Outline, Page preview, Properties, Quick switcher, Random note, Search, Slash commands, Slides, Tags, Templates, Unique note, Word count, Workspaces |
| Bases | 11 | N6 |
| Import notes | 18 | N8, N9 |
| Extending Obsidian | 7 | N10, plus out of scope (community plugins and themes); CSS snippets are in |
| Obsidian CLI | 1 (very long) | N10 |
| Web Clipper | 10 | N11 |
| Getting started | 11 | Sandbox vault ("Open sandbox vault" and the help icon) has no counterpart: Exhaust has no sample vault. Small, and good for onboarding (`GAPS.md` section F) |
| Help and support, Obsidian (mobile etc.), Home | ~12 | N5; the rest out of scope |
| Sync, Publish, Teams, Licenses, Contributing | ~50 | out of scope, except N17 and N18 |

## Where Exhaust is ahead of what the pages describe

- **Plugins are sandboxed** (no `os`, `io`, `package`, `debug`, `load`; 1000 ms and 32 MB limits; approvals file). Obsidian's own *Plugin security* page says its plugins are not sandboxed.
- **No network by default**; Obsidian's Teams page lists the connections it makes. `stubs_disabled` scans the sources for network calls.
- **Recovery journal before the file**: typed text is journaled within 200 ms, the Obsidian *File recovery* page describes snapshots every five minutes at most.
- **Search index outside the vault** and always rebuildable; Obsidian keeps its metadata cache in the config folder and offers a rebuild button.
- **Settings in plain text** (`settings.ini`, `hotkeys.ini`, `workspaces.ini`, `*.theme`), diffable and mergeable; Obsidian uses JSON files.
- **Accessibility tree for every widget** and a dump test in CI.

## A suggested order

1. **N1** first, because it costs the least and fixes the first impression: bind the existing ones, mark the rest, add the test that stops it growing back. Include N2 (tab menu and pin), N3 (colours) and N12 on the way.
2. **N5** (debug info and the startup report): small, and it makes every later report better.
3. **N4** and **N16**: small editor and properties items.
4. **N10 (URI, then CLI)**, then **N8 (Evernote, Notion, Logseq, Roam)**, then **N11**: these are how notes get *into* a desktop-only vault.
5. **N6, N7, N13** after the real libraries have run (`pdf_real`, `mpv_real`), since they depend on what the hand tests show.
6. **N17 and N18** with D4.

Nothing here is a reason to delay 0.1.0's final checks (`T5`); N1 is the only item I would call a release risk.

## What this pass did not do

- It did not run Windows or macOS.
- It did not run Bases, the PDF viewer, the importers, the canvas or the plugin manager in the real program; N6, N7, N8 and N16 are from the docs and from reading the plan, and are marked so above.
- It did not verify the 154 bound commands one by one: they are bound in `main.c`, which does not prove each does the right thing (that is the job of the tests and the hand tests).
