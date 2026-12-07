# Handoff 6 (2026-12-07)

What was done after [`handoff5.md`](handoff5.md) (commits `e7ac624` to `0bc47aa` on `dev`), what is left, and the traps. Every commit named here is green on all 13 CI jobs, except that the macOS `app_scripts_view` test failed on `7ee954b`, `22fc892` and `7973a67` for a test-script bug that `53c3153` fixed.

## 1. The owner's first hand test of an AppImage (B1, started 2026-12-06)

The owner tried an AppImage and reported problems; they are ISSUES 127 to 139, all fixed except where the row says otherwise:

- **Live preview** (`3045525`, GitHub issues 4, 6, 7 and 8): a plain click follows a link and flips a task box; reading mode flips a task box; the title keeps no selection when it loses the focus (131, 132).
- **Clicks and the title** (`fd446b3`, `f9e12d7`): a click somewhere else starts a new click series, so clicks in different places no longer count as a double click (127); a name typed in the title is applied before the mode switch (29); a tab is four spaces wide (129); the stray `SHOT` files are gone (123).
- **Settings** (`05d54f2`): the settings fill the whole pane and hide its tabs; there is a *Close settings* button (133).
- **Tables**: right-click *Insert table* and the table commands in the editor's menu (`9ce2e54`, 134); *Insert table* makes a drawn, usable table (`fce0d19`, 136); tables look and work like a spreadsheet (`77c92c5`, 139); cells are padded by display columns, so wide characters line up (`db4d5d7`, 45, partly).
- **Sanitizers**: the word-count job is no longer read after it is posted to the worker. This use-after-free was found by the `sanitizers` job (`f2302ce`, 135).

## 2. Older open issues (B1)

| Commit | Issues | What changed |
| --- | --- | --- |
| `9ce2e54` | 100, 44, 41, 87, 110(a) | Clipboard, tab menu, paths, column, calendar: no *Paste* entry when the clipboard is empty; *Move to right sidebar* in the tab's right-click menu; *Copy path from the system root* in the pane menu; the readable column follows the font size and the title lines up with the text when line numbers are on; a setting for the first day of the calendar week |
| `dc16a6d` | 115(b, c), 33 | `[interface] show_tooltips` and `tooltip_delay_ms`; buttons are lit under the pointer; a script test that Ctrl+G opens the graph |
| `9261c2b` | 40 (partly) | The pane header's title is cut to the room of the layout being drawn now |
| `c6e72a0` | 119(d) | *Add internal link* and *Add embed* follow `use_wikilinks` |
| `b0d59de` | 120(i) | Reading mode keeps its scroll position across a restart |
| `fce0d19` | 137 | Popup menus fit their labels; status messages end with "…" |
| `dad86bf` | 122(b), 119(i), 114(f), 44, 115(a) | Six fixes |
| `a5fa22d` | 26, 100, 110(b, c), 115(a), 119(i) | Calendar: year view and hover. Links: a link to a heading in the same note follows `use_wikilinks`. Tooltips: added for the close and new-tab buttons. Suggestions: the accessible name of a long suggestion is the whole name. Title: fixed for a half-scrolled title |
| `7ee954b` | 138 | A long note title is one line cut with "…"; while it is typed in, it is whole and wraps |

Each row in `ISSUES.md` has the details and the tests. The list now has 139 entries (numbers 1 to 140): 54 open or diagnosed, 6 partly fixed, 79 fixed.

## 3. Mermaid "as robust as it is in Obsidian" (the owner, 2026-12-07)

- **The seven kinds Exhaust already had** (`22fc892`, `7973a67`): every example in Mermaid's own documentation parses. The examples were read from a local clone of its docs, which was never committed. The seven kinds also gained:
  - colors and styles;
  - titles;
  - curved links;
  - subgraphs laid out as blocks;
  - `click` and `class X internal-link`;
  - the full gantt date handling.

  The details are in ISSUES 67 and 68.
- **15 new kinds**, one file each in `src/diagram/`:
  - mind map, timeline, user journey and quadrant chart (`1622b2f`);
  - git graph and XY chart (`6dfd7f1`);
  - requirement, sankey, packet and kanban (`4901a3b`);
  - block and radar (`7df8a17`);
  - C4 and architecture (`ab9765e`);
  - treemap (`0bc47aa`).

  Each kind parses every example in Mermaid's docs. Each has goldens in `tests/data/mermaid/`, a test function in `tests/test_mermaid.c` and seeds for `mermaid_random`. Mutation checks were run for each kind, and ASan and UBSan runs with leak checking were clean. `docs/formats.md` has one paragraph per kind with the syntax it reads.
- **Three new item kinds** in `ExDItem`. Each is drawn in `src/ui/diagramdraw.c` and `src/export/pdfexport.c`:
  - `EXD_BAND`: a sankey ribbon, drawn at half opacity.
  - `EXD_BLOCK_ARROW`: its outline comes from `ex_diagram_arrow_outline` and is filled by ear clipping.
  - `EXD_AREA`: a radar polygon, filled at 30% opacity.
- **A new arrow head:** `EXD_H_CIRCLE_PLUS`.
- **A shared helper from `flowchart.c`:** `dg_shape_at` and `dg_shape_size`.
- **Not built, because Obsidian's Mermaid does not draw them either:** zenuml, usecase, wardley, grid-layout, railroad, treeView, swimlanes, eventmodeling, agentflow, venn, cynefin and ishikawa (ISSUES 140).
- **What is left:** ISSUES 140, with 67 and 68 for the older kinds.
  - The C4 and architecture layouts are simple grids.
  - There are no icon packs.
  - Labels have no `<b>` or `<i>`.
  - Diagrams are still laid out on the interface thread.
  - **No one has looked at the new kinds in the real program yet.** They were only checked through `test_mermaid --ppm` renders.

## 4. Tools and traps

- `build-rel/test_mermaid tests/data/mermaid [--more] [--update]` checks the goldens. `--more` runs the per-kind tests; with `--update` it writes a missing golden.
- `--dump FILE` prints the items, and `--ppm FILE OUT` draws a picture. `--dump` exits with 0 even on an error, so check whether the first line starts with `error:`.
- The lines a parser reads are **not NUL-terminated**. Copy a value into a buffer before `dg_parse_number` (radar's `max 100` failed this way).
- Never free a name and then pass it to `dg_fail` (the treemap had this; ASan found it).

## 5. Next

1. The owner hand-tests an AppImage with their own diagrams and the fixes above.
2. The rest of B1: the 60 open or partly fixed entries of `ISSUES.md`.
3. Then B2: the GitHub issues.
