# QA scenarios: checking the real program without a person

Unit tests check functions; they passed while the real program lost a mouse click on a dialog, kept a dialog out of the screen reader's tree and left links pointing at a renamed note (ISSUES 141 to 143, all found by the scenarios below on their first run). A **QA scenario** starts the real `exhaust` binary on a fresh vault, drives it with real mouse and key events at the places where widgets are drawn, and checks what a person would check: what is on screen, what the accessibility tree says, what the files on disk hold, which note is open, which colours were drawn and how long frames took.

## Running

```bash
build-rel/qa_run build-rel/exhaust tests/qa
```

```bash
build-rel/qa_run --keep /tmp/qa --filter rename build-rel/exhaust tests/qa
```

- `ctest -R qa_scenarios` runs every `.qa` file in `tests/qa` (on Linux, Windows and macOS: the runner is portable C on SDL's process functions); `ctest -R qa_runner_fails` checks that the runner reports a failing check (`tests/qa_selftest`); `ctest -R qa_module` tests the command engine on a stand-in host.
- Options: `--keep DIR` keeps each scenario's folder (vault, config, output, failure artifacts), `--filter TEXT` runs files whose name contains TEXT, `--timeout S` (default 90) per scenario, `--verbose` prints the program's output.
- On a failure the runner prints `QA FAIL at line N: <the line>` and why (similar names are listed when a target is not found), and keeps `fail.ppm` (a screenshot) and `fail-tree.txt` (the accessibility tree) in the scenario's folder.
- Each scenario has its own vault and its own empty config, data, cache and home folders, the dummy video driver and the software renderer: nothing from an earlier run or from your own settings leaks in.

## A `.qa` file

```
title: renaming a note from its title updates the links to it
open: Home.md
file: Home.md
| # Home
file: Box/Beta.md
| Also [Home](../Home.md).
env: NAME=value
dir: Empty folder
script:
wait-for edit:Home.md 5000
click "Note title"
key end
type " Base"
key enter
within 2000 expect "button:Update links"
click "button:Update links"
within 5000 expect-file-has Box/Beta.md "Home%20Base.md"
```

Headers come first: `title:`, `open:` (the note to open, `EXHAUST_OPEN`), `file: PATH` followed by its lines, each starting with `| `, `dir: PATH`, `env: NAME=value`, `notes: N` (a generated vault of N notes, `Gen/F<i/100>/Note i.md`, each linking to the next two and to Note 0 and holding the words `alpha beta gamma i`; for big-vault checks). Everything after `script:` is the script; line numbers in messages are the `.qa` file's own. `#` starts a comment.

## Targets

A target finds a node of the accessibility tree (the same tree a screen reader reads, dialogs and popups included):

| Target | Finds |
| --- | --- |
| `Save` | a node named exactly "Save" |
| `button:Save` | a button named "Save" (roles as `dump` prints them: `window`, `group`, `label`, `button`, `text-input` (or `edit`), `list`, `list-item`, `tree`, `tree-item`, `tab-list`, `tab`; a popup menu's entries are buttons) |
| `~save` | a name containing "save", case ignored |
| `list-item:~Home` | a list item whose name contains "Home" |
| `button` | any button |
| `focus` | the focused node |
| `button:Close#2` | the second match |

Quote a target or a text with spaces: `click "button:Update links"`, `type "two words"`. Escapes: `\n`, `\t`, `\"`, `\\`.

## Commands

**Acting.** `click T`, `rclick T`, `dclick T`, `hover T` (real mouse events at the centre of the node; a node outside its scroll box is scrolled into view first; a row with no box is pressed through the tree); `click-text T TEXT [N]`, `rclick-text`, `dclick-text` (the mouse on the Nth occurrence of TEXT in an editor); `press T` and `focus-on T` (the accessibility actions); `type TEXT` (one text event per character, as a keyboard sends them); `key NAME` or `key MODS+NAME` (`key mod+e`, `key mod+n`, `key shift+tab`, `key end`, `key f2`; **write `mod+`, not `ctrl+`, for a shortcut**: `mod` is Ctrl, or Cmd on a Mac, and `ctrl+end` on a Mac only went to the end of the line, which failed `02_typing_saves` in CI; **`word+` for a move or delete by word**: Ctrl, or Alt on a Mac, where Cmd+Right goes to the end of the line, which failed `24_writing_edits` in CI); `command ID` (runs a command of the registry and fails if it is not available); `wait MS`; the older commands of `EXHAUST_SCRIPT` (`move`, `down`, `up`, `wheel`, `drop`, `clipimage`, `shot`, ...) work too.

**More acting (2026-12-07).** `hold MODS` (`ctrl`, `shift`, `alt`, `gui` or `mod`, joined by `+`; `mod` is Ctrl, or Command on a Mac) holds modifiers for every press, drag, key and wheel that follows, until `release`; `click-item T NAME`, `rclick-item`, `dclick-item`, `hover-item` act on an item drawn inside a widget that has no node of its own: a graph node by its name, a canvas card by its text, file, link or label (`~` matches part of it); `hover-text T TEXT` moves the mouse over text; *since 2026-12-10* `click-text` and its kin also work on a note in reading mode (`label:Note.md`), by the text the page draws (a word is found across the ops it is drawn in); `wheel T DY` turns the wheel over a node (DY below 0 scrolls down; `wheel X Y DY` still takes a point). **More checks:** `expect-onscreen T` and `expect-offscreen T` (whether the node's centre is inside the window and its scroll box).

**Waiting.** `wait-for T [MS]` (default 5000), `wait-gone T [MS]`, and `within MS CHECK`, which retries any check until it passes or the time is up.

**Checking.** `expect-url-opened URL [N]` (*since 2026-12-10*: the web address was handed to the browser at least N times, default 1; `qa_run` sets `EXHAUST_URL_LOG` to a file of the scenario's folder, and the program writes each address there instead of starting a browser); `expect T`, `expect-not T`, `expect-count T N`, `expect-focus T`; `expect-value T TEXT`, `expect-value-has T TEXT`, `expect-value-lacks T TEXT` (an edit's value is its text, a label's its text); `expect-view NAME` (`note`, `graph`, `canvas`, `settings`, ...), `expect-mode NAME` (`source`, `live`, `reading`), `expect-path PATH` (the active tab's file); `expect-file P`, `expect-no-file P`, `expect-file-has P TEXT`, `expect-file-lacks P TEXT`, `expect-file-is P TEXT` (the whole file, byte for byte); `expect-drawn T` (at least two colours inside the node's box: something was drawn), `expect-color T TOKEN` and `expect-no-color T TOKEN` (a theme colour token such as `colors.link` drawn inside the box); `reset-frames` and `expect-max-frame MS` (the longest frame since the reset, our own code, `EXHAUST_FRAME_LOG`'s number). With `EXHAUST_FRAME_LOG=1` set, the program prints `frame at T ms: ...` for each frame and `script at T ms: LINE` for each script line it starts (T is milliseconds since start), so a slow frame can be matched to the input that caused it. `dump [FILE]` writes the tree; `log TEXT` prints.

The script ends with `QA PASS: N checks` and exit code 0 when every line ran; the first failure ends it with exit code 1.

## The scenarios (`tests/qa`)

| File | What it proves |
| --- | --- |
| `01_startup` | the window opens with the note, the ribbon, the tree and the sidebars, each drawn |
| `02_typing_saves` | typed text reaches the file; undo takes it back |
| `03_reading_mode` | Ctrl+E and the header button switch live preview and reading |
| `04_ribbon_views` | graph, settings and a canvas open from the ribbon; a typed card is saved |
| `05_explorer_open` | the file tree opens notes and folders |
| `06_no_writes` | browsing views, modes, sidebars, graph and settings never writes a note (T-SAFE-01) |
| `07_new_note` | Ctrl+N, the title names the note, Enter goes to the text, the file is written |
| `08_palette_switcher` | the command palette runs a command; the quick switcher opens a note |
| `09_links_backlinks` | a click on a link opens the note; backlinks list the linking note; back and forward |
| `10_rename_title` | renaming from the title renames the file and rewrites wikilinks and Markdown links, with no question by default; the note's text then takes the keys |
| `11_formatting_tasks` | Ctrl+B and Ctrl+L change exactly the expected bytes |
| `12_search` | search finds text, a result opens the note |
| `13_settings_switch` | a settings switch is written to `settings.ini`, unknown keys kept |
| `14_delete_dialog` | Delete asks first; Cancel keeps, Delete removes; the dialog is in the tree |
| `15_link_commands` | the commands that follow the link at the caret open it here, in a new tab and to the right; *Delete current file* asks first (ISSUES 144) |
| `16_settings_a11y` | no settings page has a group without a name (ISSUES 147) |
| `17_graph_input` | Ctrl+G, the Ctrl+hover preview, the right-click menu of an unresolved node, a click on a node, two graphs side by side, the light theme (ISSUES 33) |
| `18_canvas_modifiers` | Shift+click adds a card to the selection (ISSUES 57) |
| `19_wheel` | the wheel scrolls the note, the reading view, the tree, search results, a settings page, the hotkeys list and the palette (ISSUES 30) |
| `20_big_vault` | 5,000 notes: the graph, search, the switcher and typing work |
| `21_plugin_rename` | a plugin's `exhaust.vault.rename` rewrites the links to the file (ISSUES 77) |
| `22_alias_link` | a click on `[[an alias]]` opens the note (ISSUES 119 a) |
| `23_writing_helpers` | Enter continues lists, numbered lists, tasks and quotes and an empty item ends them; brackets, quotes and `[[` pair; the file holds exactly what was meant |
| `24_writing_edits` | `*` twice around a selection makes bold in two undo steps; Backspace removes an empty pair; Tab and Shift+Tab move a list item; Ctrl+Backspace deletes a word |
| `25_slides_follow` | the slides follow text typed in the note while they are shown (ISSUES 71) |
| `26_plugin_reading` | a plugin reads a note shown in reading mode (`text()`, no selection or caret) and `set_text` changes it (ISSUES 79) |
| `27_preview_clicks` | one click in live preview and in reading mode follows a wikilink and a Markdown link, opens a web link and a bare address in the browser, and flips a task box (2026-12-10) |
| `28_heading_links` | a link to a heading of another note opens that note at the heading (2026-12-10) |
| `29_canvas_subpath` | a canvas file card with a subpath opens its note at that heading (ISSUES 56) |
| `30_rename_ask` | with `link_update = ask`, a rename asks first and *Update links* updates them |
| `31_rename_link_forms` | every kind of link follows a renamed note at once; code is left alone (ISSUES 154) |
| `32_rename_before_index` | a rename before the index of a big vault is ready still updates the links (ISSUES 154) |
| `33_rename_same_name` | with a same-named note in another folder, only the links to the renamed one follow (ISSUES 154) |
| `34_rename_folder_move` | a folder renamed in the explorer and *Move to folder* update the links with paths |
| `35_back_keeps_folds` | back returns to a note whose tab was closed with its folded heading still folded (ISSUES 120 f) |
| `36_font_list` | the Appearance page lists the installed fonts with a search box; the one chosen is written and shown (ISSUES 118 a) |
| `37_merge_pick` | *Merge current file* picks the note to merge into from a list with a search box; the right note gets the text (ISSUES 70) |
| `38_find_slides` | Find counts the matches on the slide shown (ISSUES 120 c) |

## For agents

Write a scenario for every feature you build or fix, in the same commit, and run it before you say the feature works. Start with `dump` to see the names the tree gives; prefer names and roles a screen reader would read over coordinates. A scenario that cannot find a control by name has found an accessibility bug: fix the name, not the scenario. A new scenario must be able to fail: break the feature for a minute and watch it fail. The engine is `src/ui/qa.c` (`include/exhaust_qa.h`), the host callbacks are `qa_*` in `src/main.c`, the runner is `tools/qa_run.c`.
