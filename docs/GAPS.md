# Gaps: where Exhaust falls short of Obsidian, and of itself

Written 2026-12-05 by an agent session (the one that built W7 to W9 and R1 to R3), at the owner's request, after reading the whole of Exhaust's documentation, its open issues and a help-page export of Obsidian that the owner supplied. It is a **review**, not a plan: [`NEXT.md`](NEXT.md) is the order of work and [`ISSUES.md`](ISSUES.md) is the list of bugs. This file says what is missing or weak, why it matters, how big it is and where (if anywhere) the plan already deals with it, so that the owner can decide what moves.

**Updated 2026-12-12:** the gaps closed by the six rounds of fixes from 2026-12-07 to 2026-12-11 (the PDF outline, page numbers and table headers, math in live preview and most of the TeX this file listed, plugin shortcuts and link-safe `vault.rename`, the merge picker, import encodings, the alias click, Find on slides) are marked as built where they are listed; the rest of the review stands as written. [`handoff7.md`](handoff7.md) lists what those rounds did.

## How to read this file

**Sources.** (1) `obsidian-help-pages.zip`, 179 Markdown pages that list Obsidian's features as a help guide for new users (not stored in this repository: it is Obsidian's text; this file describes features in its own words). I read every page's headings and about fifty pages in full; I did not read all 179 end to end. (2) Exhaust's `README.md`, `docs/formats.md`, `PROGRESS.md`, `ISSUES.md`, `NEXT.md` and the code where a claim needed checking. A claim about Exhaust is as of commit `4be6edf` (2026-12-05); a claim about Obsidian is as of the help export (which mentions Obsidian 1.14 and a 1.12.7 installer, so it is recent).

**What counts as a gap.** The README says "Exhaust's goal is feature parity with Obsidian's documented feature set". Four kinds of gap follow from that:

- **Parity gap**: Obsidian documents it, Exhaust has nothing (or a disabled stub).
- **Depth gap**: both have it, Exhaust's is plainer.
- **Confidence gap**: Exhaust has it on paper and in tests, but nobody has tried it on the real thing (real library, real system, real person).
- **Structural gap**: not a feature at all (an ecosystem, a platform, a way of learning the program).

**What is left out on purpose.** Exhaust's own *Non-goals* are not counted as gaps: a web viewer and embedded web pages; mobile apps other than the later Android port; accounts, licences, payments, credits and Teams; a hosted Sync or Publish server; PDF annotation (Obsidian has none either); compatibility with Obsidian's JavaScript plugins. About 60 of the 179 pages (Sync 15, Publish 16, Teams 6, Licenses 6, Obsidian 8, Contributing 4, the web viewer, embedded web pages and the mobile pages) are out of scope for that reason. Where a non-goal has a consequence that *is* a gap (for example "no Sync server" makes the claim that any file-sync tool works depend on conflict handling that is not built), the consequence is listed.

**Sizes** are the plan's: **S** a sitting, **M** two or three, **L** many. **Planned in** names the slice of `NEXT.md` (D1 to D12 are the depth slices, inside 0.1.0 as M4 since 2026-12-05, and X1 to X10 are the reach slices, 0.2.0 (M6); R, B, T and I are the passes, the debugging round, the measurements and the installers, also in 0.1.0) or says *not planned*.

**Obsidian things that are not part of Obsidian itself.** Calibrate "parity" against this: in the help export, the **Importer** and the **Maps** layout of Bases are *community plugins* made by the Obsidian team; the **Web Clipper** is a separate browser extension; **Sync** and **Publish** are paid services; the **Obsidian CLI** needs the 1.12 installer and the running app. Exhaust listing them as features is generous; building them is still what a user who is leaving Obsidian will look for.

## Summary

| ID | Gap | Kind | Size | Planned in | Why it ranks |
| --- | --- | --- | --- | --- | --- |
| G1 | No ecosystem: Obsidian themes, CSS snippets and plugins do not work; no directory | Structural | L, open-ended | Lua API (8b); D6; directory *(optional, later)* | Obsidian's moat |
| G2 | No phone or tablet app (Android only as a future goal; iOS never) | Structural | L | X10 | Half of note-taking is on a phone |
| G3 | The "any sync tool syncs a vault" promise rests on conflict handling that is not built | Structural | M | D4 | A promise in the README |
| **G4** | **Bases has an engine but no point-and-click front end** | Depth | L | D2 | Most visible gap in a built feature |
| G5 | Canvas is plainer than the help describes | Depth | M | D8 | |
| G6 | PDF viewer: one layout, no thumbnails, unverified on a real PDFium | Depth and confidence | M | R1 (check), later | |
| G7 | Embeds and media in a note are cards, not content | Depth | M | D3 | |
| G8 | Daily notes, templates, composer, slides are the basic versions | Depth | M | D7 and others | |
| G9 | Window management: pop-outs lack parity; stacked tabs not drawn; no *Move to right sidebar* | Depth | M | D10 | |
| G10 | Properties and suggestions leftovers | Depth | S | ISSUES 107, 110, 114 | |
| G11 | Graph leftovers | Depth | S | ISSUES 33, 46 | |
| G12 | Mermaid: 22 diagram kinds (2026-12-07); the long tail of Mermaid's newest kinds and some drawing left | Parity and depth | S to M | D5 | |
| G13 | Highlight colours (new in Obsidian) are not in the spec | Parity | S | not planned | |
| G14 | Math is source in the editor; inline equations can overlap | Depth | M | D5 | |
| G15 | Images: animated GIF and WebP show one frame; SVG is partial | Depth | S to M | ISSUES 60 | |
| G16 | Audio and video details | Depth | S | ISSUES 61, 62 | |
| G17 | PDF export prints `?` for most of the world's scripts | Depth | M | D1 | Silent data-looking loss |
| G18 | Markup details (HTML subset, JSON properties, setext) | Depth | S | not planned | |
| **G19** | **Command line, URI scheme and headless use are stubs** | Parity | M to L | X1 | Blocks G20; automation |
| G20 | Web clipper is a stub | Parity | L | extras/clipper, X-slices | Acquisition funnel |
| G21 | Importers: 4 of 16 | Parity | M each | D9 | Migration |
| G22 | Plugin API is narrow | Depth | M to L | D6 | Extends G1 |
| G23 | Language: UI English only, spell check English (US) only, right-to-left a stub | Parity | L | later | Global users |
| G24 | No help vault, no in-app help, no first-run guidance | Structural | M | not planned | Adoption |
| G25 | Windows and macOS have never run outside CI; installers not started | Confidence | L | I1 to I5 | |
| G26 | Platform settings that are stubs (frame, native menus, hardware acceleration, and so on) | Parity | S to M | not planned | |
| G27 | Hand-testing deficit | Confidence | the owner's time | T2, R1 to R3, I4 | |
| G28 | Real-device verification (PDFium, libmpv, screen readers, IME, clipboard, dialogs) | Confidence | M | R1 to R3 | |
| G29 | Speed and memory promises unmeasured; known costs on the interface thread | Confidence | M | T5, B1, D12 | |
| G30 | Test-suite health | Confidence | M | B1 | |
| G31 | Data-safety edge cases | Depth | S | B1 | Against the first promise |
| G32 | The spec has drifted and some non-goals are undecided | Structural | S | this file | |

Gaps G4 and G19 are written out in full below (the owner asked for them to be expanded); the others are shorter.

---

## Part A: ecosystem and reach

### G1. No community ecosystem

**What Obsidian has.** Community **themes** (a gallery, one-click install, updates), **CSS snippets** (any CSS file in the vault's configuration folder, switched on one by one) and **community plugins** (a directory, a restricted mode, a security page). The help export treats all three as ordinary parts of the product, and the Obsidian CLI even has commands to install, enable and reload plugins and themes.

**What Exhaust has.**
- *Themes and snippets* in **its own format** (`docs/formats.md`, *Themes*, *Snippets*): a theme is a token file, a snippet a small file in "Exhaust's own style format". Obsidian's CSS themes and snippets cannot be loaded. The README's *Non-goals* name only JavaScript plugins; CSS compatibility is not named, so it is an **undecided non-goal** (see G32).
- *Plugins* in **Lua** with Exhaust's own API (8b): sandboxed, one thread, permissions, off until allowed. Real, tested, and narrow (G22).
- *The directory* (for plugins and themes) is a disabled *(optional, later)* row.

**Why it matters.** People choose Obsidian partly for what others built on it. A user leaving Obsidian loses their theme, their snippets and their plugins on the first day, and nothing in Exhaust tells them what replaces each. This is not closed by writing more features; it is closed by (a) making the plugin API good enough that a plugin author can port something in an afternoon (G22), (b) a directory (off by default, because it needs the network), and (c) building in the behaviour the most-used Obsidian plugins provide, so the common cases need no plugin. Obsidian's own help names several of these as core plugins already (Bases replaces much of what a query plugin does; Slides, Daily notes, Templates and Unique notes are core). The ones it leaves to the community and that a user will look for first are a **calendar** (G8), a **task list across notes**, a **kanban board** (Bases has it, G4), **templater-style scripting** (templates with logic) and a **drawing board** (Canvas covers part).

**Options.** (1) Accept the gap and say so in the README (cheap, honest). (2) A *theme import* that reads the colour variables of an Obsidian theme and writes an Exhaust theme from them, never loading CSS: a partial bridge, S to M, and the only realistic one, since Exhaust has no CSS engine and *must not* add a web view or script engine (AGENTS). (3) A documented porting guide from the Obsidian plugin API to the Lua API. **Planned in:** D6 for the API, the directory is *(optional, later)*; nothing for themes.

### G2. No mobile

**What Obsidian has.** iOS and iPadOS and Android apps, with a mobile toolbar you configure, widgets, shortcuts and Siri on iOS, and the same vault.

**What Exhaust has.** Nothing, by decision: *Future goals* names an Android port (X10, large, after 0.1.0) and the *Non-goals* exclude every other mobile app, so **iOS is never**. The code keeps platform work in `src/platform/` so the Android port stays possible.

**Why it matters.** Capture happens on a phone. Without one, Exhaust is a desktop companion to whatever the user captures with elsewhere (which is why G19 and G20 matter: they are how things get *to* a desktop-only vault).

**Options.** Say plainly in the README that mobile is a non-goal for the foreseeable future; make the vault easy to open from any Markdown mobile editor (it already is: plain files); do the Android port when 0.1.0 is out.

### G3. The "any file-sync tool" promise is not yet kept

**What the README says.** Sync, Shared vaults and Publish are stubs because "any file-sync tool already syncs a vault".

**What is missing.** The claim is only true if Exhaust survives what sync tools do to a vault: conflict copies named `note (conflicted copy).md` or `.sync-conflict-…`, temporary and `~` files, a note replaced under it by a sync tool while it is open with unsaved edits, atomic renames over files, partial writes while a large attachment downloads. Exhaust's save path is careful (journal, atomic write, a conflict banner with a diff and file recovery first), the journal and session state are deliberately kept out of the vault so sync tools never copy them, and the index is outside too. What is *not* built is the part that recognises and tidies conflict copies, ignores temporary files, and has been tested against a real sync tool. That is slice **D4** and the README promises it. ISSUES 96 (a rename can re-point other links) and 98 (a snapshot name that repeats when the clocks go back) are in the same neighbourhood.

**Size** M, with a test that renames over files the way sync tools do. **Planned in:** D4.

---

## Part B: depth, where both have it and Exhaust's is plainer

### G4. Bases: an engine with no front end (expanded)

**What Obsidian's Bases is for.** A base shows files as rows, their properties as columns, and lets you *work in it*: the help describes a toolbar (view menu, Results, Sort, Group, Filter, Properties, Search, New) and treats the menus as the way in. The YAML syntax is documented separately as the advanced route.

**What the help describes, feature by feature.**
- **Filters:** a builder of rows (property, operator, value; the operators depend on the property's type) with **all / any / none** groups and nested groups, applied to *all views* or *this view*, with an **advanced filter editor** that shows the raw expression for what the rows cannot express.
- **Sort:** several sorts, drag to change their priority, options that depend on the type (A to Z, smallest to largest, old to new); each view can group by one property.
- **Group:** pick the property, an automatic or **manual** order; in manual order, show or hide each group, drag groups, and add an empty group; headings collapse and expand (not saved).
- **Properties menu:** choose and order the columns, create formulas, rename a column's heading.
- **Table cells:** edit in place with the right editor for the type; Enter toggles a checkbox or opens a formula; shift-click and keyboard selection of cells, copy and paste of cells, clear, undo and redo of property edits, Home and End and page keys, Tab to the next cell.
- **Layout:** table row height; columns resize; views and columns drag to reorder; summaries per column in the table (built-in by type: empty, filled, unique, average, max, median, min, range, standard deviation, sum, earliest, latest, checked, unchecked) and custom ones by formula.
- **Search box** over the displayed properties; **New** creates a file in the current view.
- **Results menu:** limit, copy to the clipboard (pastes into spreadsheets), export CSV.
- **Embed** a base in any file with `![[File.base]]` or `![[File.base#View]]` and as a `base` code block.
- **Layouts:** table, cards, list, kanban (needs 1.14) and map (needs the Maps plugin).

**What Exhaust has.** (Sources: README, `docs/formats.md` *Bases files and views*, ISSUES 58 and 59.)
- *The engine, fully:* the expression language with 72 functions (68 from the Bases help and four list statistics), the `note.`, `file.` and `formula.` namespaces and `this`; filters, sorts, groups and summaries read from the YAML; a run on the service thread so the interface never computes a view; results handed over finished; the table draws only the rows in view.
- *Five layouts:* table (row height), list (markers, separators), cards (size, image property), kanban (column width), map (a plain grid: the tile-based map is an optional network feature that is not built).
- *The toolbar that exists:* a **view menu** (add a view of a type, rename, delete, switch), **Results** (copy as a Markdown table, export CSV, limit, run again), **Settings** (the layout keys as a menu) and **Edit source** (the YAML in an editor).
- *Editing:* every menu change is one edit of the document, so the journal, autosave and Undo cover it; opening a base never writes it; unknown keys, their order and their style are kept.
- *In a note:* a `base` block or an embed of a `.base` file is shown in **reading mode** as the Markdown of its results.

**What is missing** (ISSUES 59, D2):
1. **Sort, Group, Filter and Properties menus.** Everything they do is in the YAML (`sort`, `groupBy`, `groupOrder`, `filters`, `order`, `properties`), so the engine already runs it; there is simply no UI to write it.
2. **A search box.**
3. **New** with the view's defaults (the command `bases.add-item` makes a note beside the base and does not apply the view's filters to it).
4. **Cell editing** of any kind: the table is read-only; clicking a name, link or address opens it.
5. **Cell selection, copy and paste of cells, clear, undo of property edits.**
6. **Drag to reorder views and columns; resize columns.**
7. **Comments in a `.base` file are lost** every time Exhaust rewrites it (ISSUES 58: libyaml does not report comments). This is sharper than it sounds: a user who has to write YAML to filter or sort will naturally comment it, and every *menu* use then deletes the comments.
8. **A base in a note is static** in reading mode and not drawn in live preview; the toolbar is only in the tab.
9. The **map** shows coordinates on a plain grid.
10. A property is typed from its first value by the index, so a column of mixed values may sort as text (ISSUES 58).

**Why it matters.** Bases is the part of Obsidian that lets a non-programmer build a reading list, a project tracker or a contact list. A feature whose help is written around menus, and which Exhaust offers only through YAML, is a feature most users of the target audience will conclude is missing. It is also the most visible gap in something that is *built*, which is worse for trust than something plainly marked *(later)*. The cost is front end only, which is why it is cheap compared with how large it looks from outside.

**How to build it, in slices** (each independently testable; the pattern is the existing *Settings* menu of the view, where a change is one edit of the document):
1. **Sort and Group menus**: pick property and direction (`sort`, `groupBy`), manual group order (`groupOrder`). S.
2. **Properties menu**: show, hide, order columns (`order`), heading names (`properties.displayName`), add a formula. S.
3. **Search box and New**: filter the displayed rows client-side; New fills in values from equality filters and the folder filter. S.
4. **Filter builder**: rows for property, operator and value over the *expression strings* the YAML stores. The hard part is the round trip: rows that parse into the builder's model are shown as rows; anything else is shown in the **advanced** editor untouched, so a filter is never rewritten into something different. M.
5. **Cell editing**, reusing the typed editors W6 built for the properties of a note (text, number, checkbox, list chips with suggestions, date calendar), with the same rule that **only what the user typed is written, never a reformat of the rest of the note's YAML**; undo through the document. M.
6. **Drag and resize**: views, columns, widths. S.
7. **Comment-preserving writes**: change the YAML *text in place* (like the property box does for a note) instead of serialising the tree. M, and the one with design risk.
8. **Embedded bases with a toolbar** in live preview (rendered blocks exist for tables and pictures; a base would be the next kind). M.
9. **Map tiles** *(optional)*: off by default, an address you set, the plain grid without it (already specified in the README). M.

**Order.** 1 to 3 first (a user can then do 90% of what the help shows without YAML), then 5 (editing is what makes it feel like a database), then 4, 6, 7 and 8.

### G5. Canvas

**What Obsidian has** (help headings): cards from notes, media, **web pages, bases and folders**; text cards with Markdown; connections with labels, colours and direction; groups, **with a background image**; zoom to fit, **zoom to selection**, reset, **jump to a group**; align and arrange; swap cards; **export as image**; canvas settings (wheel behaviour, snapping, zoom threshold for hiding card content); embed a canvas in a note; undo and redo.

**What Exhaust has.** An infinite board (6a) with text cards, file cards, link cards, groups, labelled and coloured edges, pan and zoom, snap, Ctrl-drag menu, the open JSON Canvas format kept with unknown keys, and the settings page of the help.

**What is missing** (ISSUES 56 and 57, D8): the group `background` image is read and kept but **not drawn**; opening a file card does **not jump to its `subpath`**; **`canvas.export-as-image` is unbound**; a text card shows **Markdown source with headings only** (no reading-mode rendering); the editor over a text card ignores the canvas zoom; **links in canvas cards are not in the graph or the backlinks**; `new_file_location` has no folder to use; *cards from bases and folders* are not mentioned anywhere in Exhaust's spec; zoom to selection and jump to a group are not documented as built; the Shift and Ctrl modifier reading works around the widget's mouse hook. **Size** M. **Planned in:** D8.

### G6. PDF viewer

**What Obsidian has** (PDFs page): navigation, fit width and height, **single-page and two-page (odd or even start) layouts, and "adapt to theme" which darkens a PDF in a dark theme**, search, copy text, embed (with page and height), link to a selection, export a note to PDF.

**What Exhaust has.** Table of contents, fit width and height, zoom, search with match case and highlight all, copy text, links to a selection, embed as a card. The viewer is private by design (no network, no scripts, a web link asks first).

**What is missing.** Two-page and single-page layouts, adapt to theme, thumbnails, rotation, printing, a password for encrypted files (they say they cannot be opened), selection across pages and by word or line, a link from the PDF's text to a note, the embed's `height` (read, not used) and page inside the note (G7). **And it has never run against a real PDFium**: ISSUES 63. The stand-in was written by the same hand as the viewer. R1 wrote a real test (`pdf_real`, a hand-written test PDF) but the PDFium library could not be run in the cloud session, so it runs first in CI. **Size** M for the layouts; the confidence part is R1.

### G7. Embeds and media inside a note

**What Obsidian has.** Embeds that *show their content*: a note, a heading or block, a **list** (by block id), an image with a size, **audio with a player in the note**, **a PDF page** with a height, a canvas, **search results** (a `query` block), a base.

**What Exhaust has.** All the syntax. In reading mode an embedded note and a picture draw; search results and bases draw as results.

**What is missing** (ISSUES 64, D3): an embedded **video or PDF is a card that opens a tab**, not the first frame or page inside the note; audio has play and pause only, **no position bar in the note**; a **list embed** shows the block's text; a note embedded inside a callout or a list is quoted flat; **external image addresses** are a placeholder, and the *(optional)* setting that would load them (off by default) is **not built**, so no request is ever made (privacy intact, feature absent); embeds are **not expanded in the editor's live preview** (only in reading mode and, since the rendered-blocks work, a picture or embed on a line of its own); embedded notes follow the index, so a note not yet indexed shows `[embedded: …]`. **Size** M. **Planned in:** D3.

### G8. Daily notes, templates, composer, slides

- **Daily notes:** Obsidian's core plugin opens or creates today's note with a date format and folder. Exhaust has it. The README also promises "an optional calendar", which the core plugin does not have (a community plugin does); it is **not built** (ISSUES 69, D7). `{{date}}` has **no offsets** (`+1d`); the properties merge treats a nested map as a scalar.
- **Templates:** *Insert template* offers every `.md` below the template folder, with its path, in a list with a search box (since 2026-12-11; it had no search before; ISSUES 69).
- **Note composer:** a link to a `^block` of an extracted section still points at the source; an extracted note is made beside its source (not where new notes go); an interrupted merge leaves both notes (never none) (ISSUES 70). *Since 2026-12-07 setext headings are headings; since 2026-12-11 the note to merge into is picked from a list with a search box.*
- **Slides:** a tab at the pane's width, **not a full-screen window**; a slide that does not fit scrolls instead of shrinking (*since 2026-12-09 the slides follow edits, since 2026-12-10 a short slide is centred, since 2026-12-11 Find works on the slide shown*); no transitions, speaker notes, vertical slides or overview (ISSUES 71). Obsidian's own Slides is also modest, so this is a gap of polish, not of kind.
- **Unique note creator, outline, outgoing links, tags view, random note, word count, quick switcher, command palette:** built; word count supports CJK in Obsidian (check Exhaust's counter with CJK text: not verified).

### G9. Window management

- **Pop-out windows** have only tabs and panes: **no pane menu** (the three dots do nothing), no dialogs or page preview (a command that opens one shows it in the *main* window), **no find bar** (Ctrl+F opens it in the main window), no ribbon, sidebars or status bar; a tab **cannot be dragged from one window to another**; the main window's own place and size are restored since 2026-12-11; a pop-out on a second screen was not tried (ISSUES 52, D10). Pictures are not shown in pop-outs (a texture belongs to one window: ISSUES 60).
- **Stacked tabs** are remembered and saved but **drawn like ordinary tabs** (README, sub-slice 2c). Obsidian has a visual stacked mode.
- **Move to right sidebar** is not in the tab menu, and `graph-view.open-graph-view` cannot target the right sidebar (ISSUES 44).
- **Pane history** records every tab that becomes active, so closing a tab puts its neighbour in the history (ISSUES 40); *Copy path* in the pane menu copies the path from the vault only (ISSUES 41).

### G10. Properties

Built far: typed values, the drawn table, chips, a calendar, suggestions from the vault, the pane that lists every property in the vault, rename and retype across the vault. What is missing (ISSUES 107, 110, 114): the property box is drawn inside the editor so it is **not in the accessibility tree** and a drawn cell **cannot be opened from the keyboard**; the calendar's week starts on **Sunday with no setting**; suggestions are read again from the index so a value written a moment ago is offered from the next snapshot; **JSON-formatted properties** (Obsidian reads them and saves them as YAML) are not read; nested properties and Markdown in properties are unsupported in both.

### G11. Graph

Built beyond the help (filters, groups, forces, arrows, local graph with depth, the time-lapse, dragging nodes with a link force that is raised to the fifth power). Leftovers (ISSUES 33, 46): `Ctrl+G` was never pressed in a real run; the drag's **feel was set by a test, not by a hand** (the constants `PULL_K` and the temperature); a few right-click menu cases were not exercised; the help lists a **tags toggle** (tags drawn as nodes) among the graph's filters; Exhaust's graph has no such filter (its `[graph]` filter keys are the search, orphans, unresolved names and attachments). **Size** S.

---

## Part C: content breadth

### G12. Mermaid

**Obsidian:** the whole of Mermaid (the help names flow charts, sequence diagrams and timelines among a long list) **and links to notes inside a diagram** (a class that makes a node an internal link). **Exhaust:** a hand-written renderer for **seven** kinds: flowchart, sequence, class, state, ER, pie and gantt (6d-ii and 6d-iii). Everything else (timeline, mind map, git graph, user journey, quadrant chart, XY chart, C4, sankey, block diagrams, requirement and architecture diagrams and the newer ones) shows the source or an error. And the seven are plainer than the original (ISSUES 67 and 68): links are straight lines with no curves; `classDef`, `style`, `linkStyle` and `click` are **read and ignored**; no `title`; labels drop `<b>` and `<i>`; sequence `rect` and `box` have no colour; gantt accepts only `YYYY-MM-DD`, skips no weekends, has no today line; class diagrams have no namespaces or notes; a diagram wider than the page is shrunk until its text is small; diagrams are laid out **on the interface thread**, three a pass. The editor shows the source (a rendered block draws it in live preview since the blocks work). **Size** M to L (each new kind is its own layout engine; no JavaScript engine is allowed, so none can be borrowed). **Planned in:** D5 for the styling and later kinds. **Honest note:** this is a long tail; each new kind serves few users, so it should be paced by what the owner's own notes use.

**Update 2026-12-07 (the owner: "make mermaid as robust as it is in obsidian"):** Exhaust now draws **22 kinds**: the seven above plus mind map, timeline, user journey, quadrant chart, git graph, XY chart, requirement, sankey, packet, kanban, block, radar, C4, architecture and treemap, and every example of each in Mermaid's own documentation parses. The seven gained `classDef`, `class`, `:::`, `style`, `linkStyle`, titles, curved links, coloured `rect` and `box`, subgraphs as blocks, `click` and `class X internal-link`, and the full gantt date handling (ISSUES 67, 68). Left: ISSUES 67, 68 and 140 (simpler layouts for C4 and architecture, no icon packs, no `<b>`/`<i>` in labels, layout on the interface thread). Not built because Obsidian's Mermaid lacks them: zenuml and the newest proposal kinds (ISSUES 140).

### G13. Highlight colours (not in the spec at all)

The help export documents **six highlight colours**: a colour emoji directly after the opening `==` (red, orange, yellow, green, blue, purple); typing `==` suggests them; in live preview the caret inside a highlight shows a **colour swatch**; the formatting menu has them; without an emoji the theme's highlight colour applies. Exhaust's README, `formats.md` and code know only the single `==highlight==`. This is a **spec drift** (G32): the README was written from an older help snapshot. **Size** S: a tokenizer rule, six theme tokens (the Palette would need six more colours, light and dark and both high-contrast), the reading view, the formatting menu command, and a swatch widget (the calendar widget's pattern). **Planned in:** nothing.

### G14. Math

Equations draw in the reading view (STIX Two Math with `hb-ot-math`). Missing (ISSUES 66, D5): an inline equation taller than its line (a fraction in text style) **overlaps the next line** because a line's height is fixed before the equation is known; no automatic equation numbers or `\newcommand` (*built since 2026-12-09 to 12-11: math in live preview, `\tag`, `align` and the other environments, `\substack`, `\color`, `\xrightarrow`, over- and underbraces, `\not`, `\boxed`*); kerning and the italic correction of big operators are not applied; one font weight, so `\mathbf` uses math bold letters; a screen reader reads the source; layout is **on the interface thread** with a budget of 24 new equations a pass. **Size** M.

### G15. Pictures

Seven formats decode. Missing (ISSUES 60): **animated GIF and WebP show one frame**; AVIF overlays, crops, ICC profiles and HDR are not handled; **SVG** uses a small rasteriser with no CSS, text or filters, so many real-world SVGs draw incompletely; no rotate, copy or context menu in the image tab; pictures are not shown in pop-outs; a huge picture delays a link preview behind it (one decode job at a time); a large AVIF takes seconds on the service thread. **Size** S to M.

### G16. Audio and video

Audio uses lib-Peep (WAV, FLAC), dr_mp3 and stb_vorbis, with libmpv for the rest; video is libmpv (add-on). Missing: **no queue or playlist**, the volume is not kept between runs, **no tags or cover art** shown, the player does not follow the output device when it changes, the position shown is slightly ahead of what is heard, a whole file is read into memory (up to 256 MB) (ISSUES 61); libmpv has been run against a real library once (R1; three bugs found and fixed) but **only on Linux**, and `.webm` opens as video so an audio-only webm shows no picture (ISSUES 62); **Intel Macs are refused** by the build because lib-Peep's x86-64 code is ELF only. No subtitles, audio-track choice, full screen or video in a pop-out. **Size** S per item.

### G17. PDF export

An own PDF writer (HarfBuzz subsetting, zlib) with page size, margin, landscape and downscale options. Missing (ISSUES 72 and 73, D1): **every script the built-in fonts lack is printed as `?`**: Chinese, Japanese, Korean, emoji, Arabic, Hebrew and everything else Atkinson Hyperlegible does not cover (the editor falls back to system fonts, the export does not), with no complex-script shaping, kerning or ligatures; no running headers, pictures are not re-encoded (*built 2026-12-09 to 12-11: the outline from headings, internal links to headings, page numbers, a repeated table header, folded callouts printed folded, the progress in the dialog*) (a PDF of photos is large), equation glyphs have no text map, and the save dialog was only tried by its code path. A note in Japanese that exports to a page of question marks looks like data loss to a user. **Size** M. **Planned in:** D1.

### G18. Markup details

- **HTML:** Exhaust draws "a safe subset"; Obsidian renders sanitised HTML and states that Markdown inside HTML is not processed. Equivalent in spirit; the exact supported tags were not compared.
- **Properties as JSON** (G10); **setext headings** are not found by the composer (G8).
- **`<code>[[a]]</code>`** counts as a link because it is raw HTML (ISSUES 97), against the documented rule that code holds no links.
- **Readable column** is 720 px for every editor and does not follow the font size; with line numbers on, the inline title is not aligned with the text (ISSUES 87).
- **Footnotes pane** and **inline footnotes** are built; **comments** (`%%`) are built.

---

## Part D: automation and integration

### G19. Command line, URI scheme and headless use (expanded)

**What Obsidian has.**
- **Obsidian CLI** (a 32 KB help page; needs the 1.12 installer and the running app, which it starts if needed). A single command or a **terminal interface with autocomplete, history and reverse search**. Commands take `name=value` parameters and flags; multi-line content with `\n` and `\t`; the vault is the one you are in, or `vault=`; a file is targeted by name or path; output can be copied. About a hundred commands in these groups: general (`help`, `version`, `reload`, `restart`), **Bases** (`bases`, `base:views`, `base:create`, `base:query`), **bookmarks**, **command palette** (`commands`, `command`, `hotkeys`), **daily notes** (`daily`, `daily:read`, `daily:append`, `daily:prepend`, `daily:path`), **file history** (`diff`, `history:list`, `history:read`, `history:restore`), **files and folders** (`create`, `read`, `append`, `prepend`, `move`, `rename`, `delete`, `open`, `files`, `folders`), **links** (`backlinks`, `links`, `unresolved`, `orphans`, `deadends`), `outline`, **plugins** and **themes and snippets** (list, install, enable, reload), **properties** (`property:set`, `property:read`, `property:remove`, `aliases`), **search** (`search`, `search:context`, `search:open`), **tags**, **tasks**, **templates**, **unique notes**, **vault** commands, **workspaces and tabs**, word count, and a set of **developer commands** (devtools, screenshot, console, DOM, CSS and `eval`) that the help says are for "agentic coding tools" to test and debug.
- **Obsidian URI** (`obsidian://`): `open` (a vault or a file in it, with a heading or block), `new` (create or append; content, clipboard, overwrite and silent options), `daily`, `unique`, `search`, `choose-vault`; encoding rules; x-callback-url return values; a shorthand format; a *Hook* integration; registration of the scheme on each system. An *Allow URI callbacks* setting.
- **Obsidian Headless** (open beta; Node.js): a standalone client for Sync and Publish only, to automate backups and publishing without the desktop app. Not relevant to Exhaust (non-goals).

**What Exhaust has.** *Stubs and one argument.* The settings rows *Command line* (General) and *Allow links from other programs* (`allow_uri_callbacks`, Files and links) are **disabled and labelled** (8c); the program takes **only a vault folder** on its command line and the developer's `EXHAUST_OPEN` and `EXHAUST_SCRIPT` environment variables; it handles no `exhaust://` link and registers no scheme. The plan: **X1** (M6, 0.2.0): "Command line and `exhaust://`: open a note, search, create; a link that would write a note asks first". The installers' file association (I1 to I3) is separate and, as written, has no way to open a file in a window that is already running.

**What is missing, and why each part matters.**

1. **An inter-process channel.** Exhaust runs **one process per vault** (a design choice recorded in the README's vault section), so anything that wants to reach a *running* vault window (a double-click on a note in the file manager, a URI, a CLI command) needs a small local channel: a Unix-domain socket on Linux and macOS, a named pipe on Windows, found through a per-vault file in the OS local-data folder, in `src/platform/` (no display-server code). Without it, "Open with Exhaust" starts a second process for the same vault, which is the situation the journal and conflict banner exist to survive, not to cause. **This one piece of plumbing serves three features** (file association, the URI scheme, the CLI), so it should be built once and **earlier than M6 (0.2.0)**: before the installers (I1 to I3), whose own acceptance asks for file types.
2. **A command surface over the command registry.** Exhaust has **221 registered commands** with ids and availability checks, all runnable by `ex_commands_run`. `exhaust cmd <id>` over the channel gives "everything the palette can do" with no new feature logic. S.
3. **Read-only queries that need no window.** `search`, `backlinks`, `links`, `unresolved`, `orphans`, `tags`, `properties`, `tasks`, `outline` and `base:query` all come from the index (`src/index/`, SQLite in the OS cache folder, a cache that is always rebuildable from the notes). The index and the notes layer are separate libraries from the interface, so a `--headless` mode that opens the index *read-only*, with no window and no SDL video, is **possible and would go beyond Obsidian**, whose CLI needs the app. Useful on a server, in CI, in a git hook, in a shell script. With `--json` output and stable exit codes it is also the integration surface for scripts and agent tools (the help's own pitch for its CLI). M.
4. **Writes through the app.** `create`, `append`, `prepend`, `daily:append`, `property:set`, `rename` and `move` must go through the **same code as the editor**, so the journal, the atomic write, the conflict banner and link-safe rename apply (AGENTS: never lose typed text; never write a note except by a user action). When a window is open for the vault, the write is a request to that window; when none is open, a headless write takes a lock on the vault, writes atomically, and updates the index. M. Link-safe rename already exists as a library (`include/exhaust_rename.h`: `ex_rename_plan` and `ex_rename_links` over an `ExNoteIO`, in `src/index/rename.c`), so a headless write needs a file-backed `ExNoteIO` and a lock; only the *confirmation* belongs to the interface.
5. **The URI scheme**, with **safety rules the Obsidian design does not need to be as strict about**: it is registered only when the user turns on *Allow links from other programs* (off by default, as the setting already says); `open`, `search` and `daily` act directly; **`new` and anything that writes asks first, shows what it will write, never overwrites** (the hard rule: notes are written only by an action the user takes, and a link clicked on a web page is not that action unless the user confirms); no network. S for the read actions, S for the confirmed write.
6. **Registration** of the scheme and the file types on each system in the packaging (I1 to I3); macOS needs `Info.plist` document types, Windows the registry through the platform layer, Linux the `.desktop` file (already planned, minus the scheme).
7. **A terminal interface** (autocomplete, history) is nice and **not needed**: shell completion scripts for bash, zsh, fish and PowerShell cover the use.
8. **Developer commands** (devtools, `eval`, screenshots, DOM) have no meaning in a program with no web view or JavaScript engine; the nearest Exhaust equivalents are the plugin runtime's reload and the `EXHAUST_SCRIPT` and `EXHAUST_FRAME_LOG` aids that already exist.

**Why it matters.** (a) Plain files do not give a script everything: only the app knows link-safe rename, the index, the daily note's date-formatted name, templates, typed properties, bases queries; and writing files behind an open window trips the conflict banner. (b) A URI is how launchers, calendars, shortcuts and bookmarklets link into notes. (c) The **web clipper (G20) cannot be built without this**: a browser extension cannot write into the vault, so it must hand the page to the app by URI or by native messaging to the CLI. (d) It is the cheapest way to make Exhaust useful to someone whose workflow is mostly in the terminal or driven by scripts and assistants, a group that is growing and that Obsidian only recently began to serve.

**Rules to keep.** Off by default (the URI), local channel only, nothing overwritten, writes confirmed when they come from outside, no secrets on the command line, the channel readable only by the user (a socket in a private folder; a pipe with the user's ACL).

**Suggested order.** (1) The channel plus `open <file>` for file association, `cmd <id>`, and the `open`, `search`, `daily` URIs. (2) Headless read-only queries with `--json`. (3) Confirmed `new` and `append`. (4) Headless writes with a vault lock. (5) The clipper handoff (G20). **Size** overall M to L; the first step is S to M.

### G20. Web clipper

**What Obsidian has.** A free **browser extension** for the main browsers: capture a page or a selection, **templates** (note name, location, properties and content) with **variables** from the page (metadata, selectors, schema.org data, a `prompt` variable), **filters** you chain (`{{variable|filter}}`; dates, text, lists and more), **template logic** (conditionals, loops and assignment), a **highlighter** that remembers what you marked, a **Reader** mode, and an **Interpreter** that uses a language model to extract, summarise or translate (it needs the network and a provider).

**What Exhaust has.** `extras/clipper/` holds a README that says it is a stub, and a disabled *Web clipper* row in the Plugins settings. The README's plan is "a small extension for your own browser that saves pages into the vault; Exhaust itself has no browser". JavaScript is allowed only there (AGENTS).

**What is missing.** All of it. **Hard dependency: G19** (the extension needs a way to hand content to a running or stopped vault). Design questions that are the owner's: whether the clipper converts HTML to Markdown itself (the importers already contain an HTML-to-Markdown converter in C; an extension would need its own in JavaScript or would send HTML for Exhaust to convert); whether templates use Exhaust's own template variables and date formatter; and whether an **Interpreter** is acceptable at all: a model call is a network request to a third party with the page's content, against the privacy rule. Recommended: **no Interpreter** (or strictly opt-in with a local model), no accounts. **Size** L, after G19. **Planned in:** not scheduled (the README says *later*).

### G21. Importers

**What Obsidian has.** The Importer plugin (an official community plugin) imports from **16 sources**: Markdown and plain-text folders, HTML, CSV, Textbundle, **Airtable, Apple Journal, Apple Notes, Bear, Craft, Evernote, Google Keep, Logseq, OneNote, Notion, Roam, Tomboy and Gnote**, with importer templates for naming and layout.

**What Exhaust has.** Four built (Markdown or plain-text folders, HTML, CSV, Textbundle) with importer templates, a progress dialog with *Cancel*, on a thread of its own, and a rule that **nothing already in the vault is ever replaced** (`name 2.ext`). The other twelve are **disabled, labelled entries**.

**What is missing.** The twelve; and in the four that exist (ISSUES 74): **no preview of what an import will do and no undo**, only a folder can be chosen (a single file only for CSV), HTML pictures that are not files next to the page stay links, text in an encoding other than UTF-8, UTF-16 with a mark or Windows-1252 is read as Windows-1252 (*converted since 2026-12-11*), a CSV is read whole into memory, and the system's file dialogs were only tried by their code path. **Why it matters:** an importer is how someone *switches*; Notion, Evernote, Apple Notes, Bear and Google Keep are where most people are coming from. The formats vary a lot in difficulty (Evernote's ENEX is XML; Notion's export is Markdown plus CSV with ID-suffixed names; Apple Notes has no file export and is read from a database or a script; Keep is JSON per note). **Size** M each, S for Bear (Textbundle-like) and Logseq (Markdown with conventions). **Planned in:** D9, "importers by demand".

### G22. The plugin API is narrow

Real and tested (8b): sandboxed Lua 5.4.7 with no `io`, `os`, `package`, `debug` or `load`; one state per plugin, all on **one thread**; 1000 ms for a load or a callback and 32 MB of memory; permissions declared in a manifest and approved in `.exhaust/plugins.ini`; **no network** in 0.1.0. What a plugin author cannot do yet (ISSUES 77 to 79, D6): **read the index, the links or the properties**; have a pane **saved with the session** (a plugin pane comes back as "its plugin is not running"; at most 16 panes); work on a graph or canvas (`exhaust.editor.*` works on the focused editor and, since 2026-12-09, a note in reading mode; `exhaust.editor.path()` names the open note) (*since 2026-12-07 `vault.rename` rewrites the links, since 2026-12-11 plugin commands take shortcuts*); add **settings pages**, **views** and **file types** (the README promises "new commands, panes, views and file types"); ship **example plugins**. **Why it matters:** this is the answer to G1. **Size** M to L; also needs a *porting guide* and a directory to be an ecosystem at all.

---

## Part E: language and locale

### G23. Language

- **Interface language:** Obsidian is translated by volunteers into many languages, chosen in General and when creating a vault. Exhaust's *Language* row is a **disabled stub**; the program is **English (US) only**. Making it translatable means moving every string into a table, which touches every file in `src/ui/`; **the later it is done the more strings there are**, and each string added today without a key is a string to convert. Decide early whether 0.1.0 ships the *mechanism* (strings keyed, one language) even if it ships only one language. **Size** L for the conversion, then volunteers.
- **Spell check:** Obsidian uses the system's spell checker and lets you pick several languages. Exhaust has its **own checker** (`PFX`, `SFX`, `REP`, `KEY`, no compounding) with **English (US) only**, and `spellcheck_languages` is a stub. Anyone writing in another language sees every word underlined, or turns the checker off. **Size** M per language family (compounding languages such as German and Finnish need what the checker deliberately lacks).
- **Right-to-left text:** the README lists RTL as an Editor display option; `rtl` is a **stub**. Arabic, Hebrew, Persian and Urdu writers need it; shaping, bidi order and cluster boundaries are built and tested (`shaping`), the layout and caret handling are not. **Size** L (the editor's row model, hit testing, selection and wrapping all assume left to right).
- **Input methods:** composition now follows the focused field (R3) and a commit is never paired (W4), but **no real input method has been tried on any system** (G28).
- **Fonts and fallback:** the editor falls back to system fonts per character; the PDF export does not (G17); emoji use the system's emoji font and Exhaust bundles none (so a system without one shows boxes).
- **Word count in CJK:** Obsidian's counts CJK words; Exhaust's counter was not checked with CJK text.
- **Dates and numbers:** a Moment-style formatter is built; localised month and weekday names are not (English only).

---

## Part F: onboarding and documentation

### G24. No help vault, no in-app help, no first run

**What Obsidian has.** Its help *is a vault* (the export is that vault), a **sandbox vault** you open from the left sidebar or the command palette to explore without touching your data (it doubles as a way to tell whether a bug is the app, a theme or a plugin), a glossary, "create your first note" and "link notes" guides, and a Help icon beside the vault switcher.

**What Exhaust has.** A settings row labelled *help* (a stub, not built), the README, `docs/formats.md` (a contract for developers, not a guide), and screens that explain themselves in one line each. There is **no sample vault, no first-run tour and no in-app help**. The README's values say "a simple environment in which to use complex features"; for a person who has not read the README, discovering `Ctrl+P`, `[[`, `/`, `Ctrl+E` or that Bases exist is up to them. **Why it matters:** the first ten minutes decide whether anyone reaches the features this file lists. **Options:** (1) a **help vault shipped in the install** (Markdown files in Exhaust's own words, so it is also the best test vault and a live demo of every feature), opened read-only from the vault manager and a Help button; (2) a one-time hint strip on the empty first note; (3) a keyboard-shortcut cheat sheet generated from the command registry (the data exists). **Do not copy Obsidian's help text** (AGENTS, *Licensing of reference material*): write it. **Size** M for a first help vault, then it grows with the program. **Planned in:** not planned.

---

## Part G: platform and distribution

### G25. Windows and macOS have never run outside CI

Everything platform-specific was written in a Linux container and **seen only through CI**: the Windows watcher (`ReadDirectoryChangesW`) and the macOS one (FSEvents) (ISSUES 54), the UI Automation and NSAccessibility screen-reader adapters (ISSUES 53), the native trash, the clipboard, drops, file and folder dialogs, system fonts folders, high-DPI behaviour, `Cmd` against `Ctrl`, lib-Peep's Windows and macOS builds (ISSUES 61), dav1d and libwebp on both (ISSUES 60), the macOS mpv test that failed once (ISSUES 111). The **installers are not started** (slice 9: AppImage, Windows zip, macOS dmg), the build is **unsigned** (SmartScreen and Gatekeeper warn; code signing and notarisation are "not in 0.1.0" by decision), **Intel Macs are refused** by the build (lib-Peep), there is **no auto-updater by design** and an optional manual check, and file association and URI registration are not built. **Why it matters:** two of the three target systems have had no human use. **Planned in:** R2 and R3 (artifacts of the plain build, added 2026-12-05), I1 to I5. **Size** L, mostly the owner's time and a fix round.

### G26. Platform settings that are stubs

These rows exist, are **disabled and labelled "Not in this version"**, and do nothing (`docs/formats.md`, *Stubs*): `language`; `startup_notice` (a notice when start-up is slow); `hardware_acceleration`; `translucent_window` (macOS); `native_menus`; `window_frame` (custom, native or hidden); `settings_in_new_window`; `rtl`; `spellcheck_languages`; `config_folder` (use another name for `.exhaust`); `app_icon`; and the **Command line** row. Obsidian's Appearance, Interface and General pages describe all of these. Also: a change of the system's **high-contrast** setting after start is **not noticed** (read once; macOS is not detected) (ISSUES 51); **Vim key bindings** are a deliberate stub (not in 0.1.0), as is the **Audio recorder**, the **Keychain** page and the **community directory**. **Size** S to M each. Several are cheap and visible (window frame, native menus, startup notice); none is planned.

---

## Part H: confidence

These are gaps between *built* and *proven*. They matter more than their size suggests because the README's first values are "nothing is ever lost" and "fast and never in the way".

### G27. The hand-testing deficit

The owner has hand-tested slices up to 4d and a few things after; per `PROGRESS.md` and the handoffs, **nothing built from 5b onward** (the graph options and dragging, the canvas, Bases, media, math, Mermaid, PDF export, importers, the settings screens, hotkeys, themes, workspaces, pop-outs, plugins) and **nothing built from 2026-11-28 on** (typing helpers, drawn blocks, the writing-area look, W1 to W9, the icons, tooltips, fonts, links, find in reading mode) has been tried by hand beyond a few AppImages. The owner has since started reporting issues from an AppImage (some are now GitHub issues). `T2` (a build for the owner to try) was the plan's first recommendation. `docs/HANDTEST-R1-R3.md` is the list for the real libraries, screen readers and input methods.

### G28. Real-device verification

- **PDFium:** the test and a test document are written (R1); **it has not been run** (the library could not be run in the cloud session; CI's first run failed on the download). The viewer remains verified only against a stand-in (ISSUES 63).
- **libmpv:** run for the first time against a real Linux library on 2026-12-05 (three bugs found and fixed). Not run on macOS or Windows; no package build (ISSUES 62).
- **Screen readers** (Orca, NVDA, VoiceOver): never tried; the Linux bridge is read by a test client in CI; set text and scroll are not routed; only the first 2000 rows are exposed (ISSUES 53).
- **Input methods** (Chinese, Japanese, Korean): never tried; composition routing was found wrong by reading and fixed (ISSUES 122).
- **Clipboard** with other programs (rich text, pictures, files), **file and folder dialogs**, **drops from a file manager**: tried only against stand-ins (`clipimage`, `cliphtml`, `EXHAUST_IMPORT_SOURCE`, `EXHAUST_EXPORT_PDF_TO`) (ISSUES 83, 86).
- **Look and feel:** the writing area was restyled on the strength of screenshots from a dummy display, not a real one (ISSUES 89).
- **Wayland and X11** both: the README requires both; only X11-like dummy runs are routine.

### G29. Speed and memory: promised, unmeasured, with known costs

- **The two promises** (warm start under 1 second; memory under 200 MB on the performance vault) have **no test** (`release_checks` does not exist). By the owner's order of 2026-12-05 they are measured **last**, in T5, after the debugging round B1 and the depth slices (M4), on all three systems and before any installer is built.
- **Known work on the interface thread** that grows with the data: the vault tree is **rescanned on the interface thread** after outside changes and several actions (ISSUES 105; "a stall in a very big one"); **equations** (24 a pass) and **Mermaid diagrams** (3 a pass) are laid out on the interface thread; the **status bar's word count** copies the note's text every 300 ms after a change (ISSUES 51); the *Settings* and some pages rebuild whole.
- **Scale:** nothing has been run on a 50,000-note vault (D12); the graph, the search and the status bar are the likely places.
- **The suite's own budgets** (`frame_budget`, `editor_cost`, `graph_frame`) are measured in CPU time and are guarded in CI, which is the right substitute until T5.

### G30. Test-suite health

- **Flaky tests:** `plugins_page` under the sanitizers, `graph_frame`, `frame_budget`, `search_perf` (ISSUES 92 and 94), `a11y_atspi` (ISSUES 75; it now prints what it sees when it fails), `mpv_loader` on macOS (ISSUES 111). They need many green pushes in a row before they are closed; B1 is where that evidence is gathered.
- **Stand-ins:** `mpv_loader`, `media_view`, `pdf_loader`, `pdf_viewer`, `pdf_private` run against stand-in libraries written by the code's author; they assert the stand-in's values and cannot be run against a real library (R1 added `mpv_real` and `pdf_real` beside them).
- **`app_scripts` is wait-dominated:** about five minutes of mostly scripted waits in one test (its timeout is now 600 s; ISSUES 119 (j)); a parallel split by topic is a cleanup.
- **Platform coverage:** the shell-script tests (`app_scripts`, `popout_windows`) do not run on Windows.
- **Fuzz targets** run 60 seconds each in CI; none has run for long.
- **Sanitizers:** ASan and UBSan run in CI (slow, last to finish); the real-library tests must not run under the leak checker (the libraries leak at load).

### G31. Data-safety edge cases (against the first promise)

All small, none reproduced in use, all in `ISSUES.md`: **typing in a title and then switching edit and reading mode may lose the rename** (ISSUES 29); a **rename or move can re-point other wikilinks** because links resolve by name, nearest folder first (ISSUES 96); a **snapshot name** has second resolution in local time, so in the hour that repeats when the clocks go back two snapshots can share a name and the second replaces the first (ISSUES 98); frontmatter and code edge cases in the extractor (ISSUES 97); folds are saved **by line number**, so a note edited outside between two sessions may fold other headings (the note is never changed) (ISSUES 120); the **Windows and macOS file watchers** are untried (G25), so "a change made outside is noticed within a second" is unverified there; the **hunt programs** in `tests/hunt/` (written to break things; 16 of 18 failed when first run, most are fixed, ISSUES 95 to 98) are a useful seed for B1.

---

## Part I: the spec itself

### G32. Spec drift and undecided non-goals

- **The README was written from an older snapshot of Obsidian's help.** Things in the export that the README lacks: **highlight colours** (G13); the **Obsidian CLI** and **Headless** pages (G19; the README mentions only "a command line … (later)"); the **Properties** JSON format and its "not supported" list; canvas **cards from bases and folders**; the **sandbox vault** (G24); **kanban** (Exhaust already has it) and **Maps** (Exhaust has a grid); that **Importer** is a plugin. A pass that updates the README's feature statements against the current help would also remove claims Obsidian no longer makes.
- **Undecided non-goals:** (1) **CSS theme and snippet compatibility** (G1): decide yes (a colour-variable import only), or add it to the non-goals so nobody expects it. (2) **iOS** is excluded by *Non-goals* ("mobile apps other than the Android port") but the README's *Future goals* only discusses Android; say so in one line. (3) **Interpreter-style AI in the clipper** (G20): say no, or opt-in with a local model. (4) **A help vault** (G24) is not a non-goal; it is simply unlisted. (5) **Translations** (G23) are listed *(later)* with no date.
- **Counts in the README and plan** that are out of date or promise more than is built should be checked in the B1 round: for example the *Stubs* paragraph of `docs/formats.md` still lists settings that W7 and W8 have since made real (`font_*`, `quick_font_size`, `always_focus_new_tabs`, `link_format`, `use_wikilinks`, `delete_attachments`).
- **The numbered plan** (`docs/0.1.0.md`) was not edited for the writing-area, trust and pass slices; R4 of `NEXT.md` brings it up to date before the tag.

---

## Where Exhaust is ahead, so the picture is fair

The help export describes none of these for Obsidian: **a recovery journal** that makes closing, a crash, a kill or a power cut lose nothing, with atomic writes that keep line endings, byte-order marks, permissions and symlinks; **a conflict banner with a diff** when a file changes outside while there are unsaved edits; **file recovery snapshots kept outside the vault** and restorable with a diff; **no network at all by default**, with the network features individually named and off; **a hard promise that notes are written only through an action the user takes** and that YAML and Markdown the user did not edit are never reformatted; **a native program with a small install** (a measured core install of about 15 MB against a 25 MB budget) and no web view; **accessibility designed in** (a tree for every widget, high-contrast themes, scalable text, a screen-reader bridge); **an index that is a cache** and always rebuildable; **Bases with a real expression engine** (72 functions) that runs off the interface thread; **kanban and a time-lapse graph** already built; **in-note find, multiple cursors and rectangular selection, smart lists and pairing, a drawn table you edit in place**; and **a documented, frozen set of formats** (`docs/formats.md`) so that settings, themes, workspaces and plugin manifests survive upgrades.

---

## A suggested order, by what a person leaving Obsidian would hit

This is a recommendation for the owner to accept or change; `NEXT.md` stays the plan. Items marked **pull forward** are not yet where this file would put them.

**Before the 0.1.0 tag** (the plan: R1 to R3, then B1, then the depth slices D1 to D12, then T5, then the installers):
- **Pull forward the IPC channel of G19** (file association needs it; the installers I1 to I3 want it). Keep the rest of X1 where it is.
- **B1 should include**, beyond the open ISSUES: the stale *Stubs* paragraph, the README drift of G32, the title-rename loss (ISSUES 29), the alias click (ISSUES 119), the *Settings* stubs that are cheap to finish (window frame, native menus, startup notice, G26), and the keyed-strings decision of G23.
- **Write the first help vault** (G24) as part of R-series hand-testing: the owner will be writing test notes anyway.
- **Decide the three undecided non-goals** of G32.

**Depth, now inside 0.1.0 (M4, between B1 and T5):** D2 first (G4, in the slice order above), then D9 (the five importers people ask for first), D1 (non-Latin PDF export), D3 and D8 (embeds, canvas), D10 (pop-outs), D7 (daily notes), D5 (Mermaid styling, inline math), D6 and D4. **Add** highlight colours (G13, S), two-page and adapt-to-theme PDF (G6, S to M), and a theme-colour import (G1, S to M).

**0.2.0 (reach, M6):** the rest of X1 (headless queries, confirmed writes, headless writes), the web clipper (G20), translations and right-to-left (G23), and X10 (Android) when 0.1.0 is out.

## What this review did not do

It did not read all 179 help pages in full; it did not run Obsidian or compare behaviour, only documentation; it did not measure Exhaust's performance; and it treats the help export as the definition of Obsidian's feature set, which is the README's own definition. Where an Exhaust claim comes from `ISSUES.md` or `PROGRESS.md` it is only as current as those files (several of their *Not built* lists were written slices ago; the ones marked *(check)* above were not re-verified in code).
