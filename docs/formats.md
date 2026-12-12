# Exhaust file formats and names

This file is the source of truth for every name that `AGENTS.md` freezes after release: setting keys, theme tokens, snippet grammar, hotkey, workspace and plugin files, slash commands and the Lua API. **Add a key or name here before adding it to the code.** After a release, never rename or remove one; to change it, add a new name and migrate the old value on load. Unknown keys are kept and written back unchanged.

Each item has a name, a type, a default and the version it first appeared in ("since"). Defaults for settings follow the states shown in `screenshots/settings/` where a screenshot shows one; values marked *TODO-verify* could not be confirmed from the screenshots or the Obsidian Help pages and must be decided before the key is implemented.

*TODO-verify* items are assigned: none for the settings keys and commands any more (7c settled the command list and the macOS defaults). The slash-command list is done (see Slash commands), ahead of 3d.

Types: `bool`, `int`, `percent`, `string`, `path` (relative to the vault), `color` (`#rrggbb` or `#rrggbbaa`), `list` (comma separated), `enum(a|b|c)`.

## settings.ini

A plain text INI file in the vault's `.exhaust` folder (and a global copy in the OS config folder). Sections in square brackets, `key = value` lines, `#` comments. Keys are lowercase with underscores.

**How the file is used (sub-slice 2d).**
- *Layers.* A key is read from the vault's `<vault>/.exhaust/settings.ini`; if that file does not set it, from the global `settings.ini` in the OS config folder; if that does not either, the default in the tables below. With no vault open, changes go to the global file.
- *Generated table.* The table of known keys in the code is generated from the tables in this section at build time (`tools/gen_tables.c`), so a key exists in the code only if it is here. A key's type decides what is accepted: `bool` is `true` or `false` (`yes`, `no`, `on`, `off`, `1` and `0` are read too, in any case: a hand-edited `True` or `YES` is read like `true` and `yes`; and written back as `true` or `false` when Exhaust changes the key), `int` and `percent` are whole numbers, `color` is empty or `#rrggbb` or `#rrggbbaa`, an `enum` is one of its listed values (an enum whose list says `...` is read as free text until its values are decided). A stub (`false (stub)`, for Sync and Publish) cannot be turned on.
- *Write-through.* Every change is written at once (on a worker thread, as an atomic replace), not when Exhaust exits.
- *Nothing the user wrote is lost.* A change edits the text of the file in place: comments, blank lines, the order of sections and keys, keys and sections Exhaust does not know, line endings (LF or CRLF), a byte-order mark and a trailing `# comment` after a value all stay exactly as they were; a new key goes at the end of its section and a new section at the end of the file. When a key appears twice the last line counts (as when reading) and is the one changed. A value that does not fit its type is ignored when reading (the next layer applies) and is left in the file untouched.
- *Reading never writes.* The `.exhaust` folder is created by the first change, not when a vault is opened.
- *Unknown keys* can be read through the settings API and are never created by it; plugins and later versions own them.
- Since: 0.1.0.

### [general]

| Name | Type | Default | Since |
| --- | --- | --- | --- |
| `language` | string | `en` | 0.1.0 |
| `startup_notice` | bool | `false` | 0.1.0 |
| `first_day_of_week` | enum(sunday\|monday\|tuesday\|wednesday\|thursday\|friday\|saturday) | `sunday` | 0.1.0 (ISSUES 110: the first column of the calendar under a date's box in the properties of a note; D7's calendar of daily notes is to use it too) |
| `command_line` | bool | `false` (stub) | 0.1.0 |
| `hardware_acceleration` | bool | `false` (stub; `true` once it is built) | 0.1.0 |

### [appearance]

| Name | Type | Default | Since |
| --- | --- | --- | --- |
| `color_scheme` | enum(dark\|light\|system) | `system` | 0.1.0 |
| `accent_color` | color | empty (the theme's accent) | 0.1.0 |
| `theme` | string | `exhaust` | 0.1.0 |
| `snippets_enabled` | list | empty | 0.1.0 |
| `font_interface` | string | `Atkinson Hyperlegible` | 0.1.0. Works since W7: the family of the interface (see *Fonts (W7)*). |
| `font_text` | string | `Atkinson Hyperlegible` | 0.1.0. Works since W7: the family of the text of notes. |
| `font_mono` | string | `Atkinson Hyperlegible Mono` | 0.1.0. Works since W7: the family of code. |
| `font_size` | int | `16` | 0.1.0. Works while the program runs since W7 (it was read only at the start): 8 to 48. |
| `quick_font_size` | bool | `true` | 0.1.0. Works since W7 (it was a stub that read as off): Ctrl (Cmd on a Mac) and the wheel over a note change `font_size`. |
| `app_icon` | path | empty (stub) | 0.1.0 |
| `translucent_window` | bool | `false` (macOS only) | 0.1.0 |
| `high_contrast` | enum(off\|on\|system) | `off` | 0.1.0 (7f). See *Shell: status bar, ribbon, zoom, high contrast and window size (7f)*. |
| `window_width` | int | `1100` | 0.1.0. Since 7f the size of a window that has no saved size, between 400 and 10000. |
| `window_height` | int | `750` | 0.1.0. Since 7f as `window_width`. |

### [interface]

| Name | Type | Default | Since |
| --- | --- | --- | --- |
| `show_tab_title_bar` | bool | `true` | 0.1.0. **Works since 5d:** it shows or hides the pane header, the strip of back and forward arrows, the title, the reading switch and the three-dot menu under the tab strip of every pane (the plan of 5d called the switch `show_pane_header`; this key, from the settings page "Show tab title bar", is the same thing and is used instead of a second name). The pane menu (the three dots, and a right click on a tab, which makes that tab the one shown and opens the same menu at the pointer; ISSUES 44) has *Copy path from vault* and *Copy path from system root* for a note, as the explorer's *Copy path* does (ISSUES 41). |
| `show_ribbon` | bool | `true` | 0.1.0. Works since 7f. |
| `show_tooltips` | bool | `true` | 0.1.0 (ISSUES 115). Works while the program runs: the name of an icon button appears below the pointer after `tooltip_delay_ms`; off, it never does. |
| `tooltip_delay_ms` | int | `500` | 0.1.0 (ISSUES 115). Works while the program runs: how long the pointer rests on an icon button before its tooltip appears, 0 to 3000. |
| `ribbon_items` | list | empty (all) | 0.1.0. Works since 7f: the command ids whose buttons the ribbon shows; see *Shell*. |
| `zoom_percent` | percent | `100` | 0.1.0. Works while the program runs since 7f: 50 to 400. |
| `native_menus` | bool | `false` | 0.1.0 |
| `window_frame` | enum(custom\|native\|hidden) | `hidden` | 0.1.0 |
| `settings_in_new_window` | bool | `false` | 0.1.0 |

### [editor]

| Name | Type | Default | Since |
| --- | --- | --- | --- |
| `default_view` | enum(editing\|reading) | `editing` | 0.1.0 |
| `default_mode` | enum(live_preview\|source) | `live_preview` | 0.1.0 |
| `show_mode_in_status_bar` | bool | `true` | 0.1.0 |
| `inline_title` | bool | `true` | 0.1.0 (works since 4d: the note's name as a title above the text, in every pane, scrolling with the text; Enter renames the file. A name too long for one line is cut with "…" while the title is not typed in, and wraps to show the whole name while it is: ISSUES 138, 2026-12-07) |
| `readable_line_length` | bool | `true` | 0.1.0 |
| `strict_line_breaks` | bool | `false` | 0.1.0 |
| `properties_in_document` | enum(visible\|hidden\|source) | `visible` | 0.1.0 |
| `property_suggestions` | bool | `true` | 0.1.0 (ISSUES 114 f). Works while the program runs: off, the box of a property offers no names or values from the vault (the types the vault gives a name are still used). |
| `live_preview_blocks` | bool | `true` | 0.1.0 (the settings pass; live preview draws tables, equations, diagrams, pictures and the properties) |
| `fold_heading` | bool | `true` | 0.1.0 |
| `fold_indent` | bool | `true` | 0.1.0 |
| `line_numbers` | bool | `false` | 0.1.0 |
| `indent_guides` | bool | `true` | 0.1.0 |
| `rtl` | bool | `false` | 0.1.0 |
| `spellcheck` | bool | `true` | 0.1.0 |
| `spellcheck_languages` | list | `en_US` | 0.1.0 |
| `auto_pair_brackets` | bool | `true` | 0.1.0 |
| `auto_pair_markdown` | bool | `true` | 0.1.0 |
| `smart_lists` | bool | `true` | 0.1.0 |
| `indent_with_tabs` | bool | `true` | 0.1.0 |
| `indent_width` | int | `4` | 0.1.0 |
| `paste_html_as_markdown` | bool | `true` | 0.1.0 |
| `paste_url_on_selection` | bool | `true` | 0.1.0 (the look-and-feel pass) |
| `vim_mode` | bool | `false` (stub) | 0.1.0 |

### [files]

| Name | Type | Default | Since |
| --- | --- | --- | --- |
| `default_file` | enum(last_opened\|empty\|note\|daily_note) | `last_opened` | 0.1.0. Decided in 7a: what is open when a vault is opened and nothing was asked for (an `EXHAUST_OPEN` or a note given on the command line wins): `last_opened` the tabs of the last session, `empty` one empty tab, `note` the note named by `default_file_note` (an empty tab if it does not exist), `daily_note` today's daily note (Daily notes is slice 6e-i, not built: until then it behaves as `last_opened`). |
| `default_file_note` | path | empty | 0.1.0 (7a). The note `default_file = note` opens. |
| `always_focus_new_tabs` | bool | `true` | 0.1.0. Works since W8 (it was a stub that read as off): see *Links the way you ask (W8)*. |
| `sort_by` | enum(name\|modified\|created) | `name` | 0.1.0 |
| `sort_descending` | bool | `false` | 0.1.0 |
| `new_note_location` | enum(vault\|folder\|same_folder\|subfolder) | `vault` | 0.1.0 |
| `new_note_folder` | path | empty | 0.1.0 |
| `attachment_location` | enum(vault\|folder\|same_folder\|subfolder) | `vault` | 0.1.0 |
| `attachment_folder` | path | empty | 0.1.0 |
| `attachment_subfolder` | string | empty | 0.1.0 |
| `link_format` | enum(shortest\|relative\|absolute) | `shortest` | 0.1.0. Works since W8: how a new link names its target (see *Links the way you ask (W8)*). |
| `auto_update_links` | bool | `true` | 0.1.0 |
| `link_update` | enum(ask\|automatic\|off) | `automatic` | 0.1.0 (4c; the default was `ask` until 2026-12-10, when the owner asked that links follow a renamed note whenever `auto_update_links` is on) |
| `use_wikilinks` | bool | `true` | 0.1.0. Works since W8 (it was a stub that read as off): new links are `[[wikilinks]]`; off writes Markdown links. |
| `show_all_file_types` | bool | `false` | 0.1.0 |
| `confirm_delete` | bool | `true` | 0.1.0 |
| `rename_folder_on_double_click` | bool | `true` | 0.1.0 (4d): double-clicking the name of a folder in the file explorer edits it in place; never for notes. The switch is on the *Files and links* page of the settings screens (7a) |
| `delete_attachments` | enum(ask\|always\|never) | `ask` | 0.1.0. Works since W8: what happens to the attachments only a deleted note used (see *Links the way you ask (W8)*). |
| `trash_mode` | enum(system\|vault_trash\|permanent) | `system` | 0.1.0 |
| `excluded` | list | empty | 0.1.0 |
| `config_folder` | string | `.exhaust` | 0.1.0 |
| `allow_uri_callbacks` | bool | `false` | 0.1.0 |
| `autosave_idle_ms` | int | `1000` | 0.1.0 |
| `autosave_max_ms` | int | `5000` | 0.1.0 |
| `journal_flush_ms` | int | `200` | 0.1.0 |

### [features]

One switch per built-in feature, `true` or `false`. Defaults follow the Core plugins screenshots. Sync and Publish are stubs and stay disabled.

| Name | Type | Default | Since |
| --- | --- | --- | --- |
| `audio_recorder` | bool | `false` (stub) | 0.1.0 |
| `backlinks` | bool | `true` | 0.1.0 |
| `bases` | bool | `true` | 0.1.0 |
| `bookmarks` | bool | `true` | 0.1.0 |
| `canvas` | bool | `true` | 0.1.0 |
| `command_palette` | bool | `true` | 0.1.0 |
| `daily_notes` | bool | `true` | 0.1.0 |
| `file_recovery` | bool | `true` | 0.1.0 |
| `files` | bool | `true` | 0.1.0 |
| `footnotes` | bool | `false` | 0.1.0 |
| `graph` | bool | `true` | 0.1.0 |
| `importer` | bool | `true` | 0.1.0 |
| `note_composer` | bool | `true` | 0.1.0 |
| `outgoing_links` | bool | `true` | 0.1.0 |
| `outline` | bool | `true` | 0.1.0 |
| `page_preview` | bool | `true` | 0.1.0 |
| `properties_view` | bool | `true` | 0.1.0 |
| `publish` | bool | `false` (stub) | 0.1.0 |
| `quick_switcher` | bool | `true` | 0.1.0 |
| `random_note` | bool | `false` | 0.1.0 |
| `search` | bool | `true` | 0.1.0 |
| `slash_commands` | bool | `false` | 0.1.0 |
| `slides` | bool | `false` | 0.1.0 |
| `sync` | bool | `false` (stub) | 0.1.0 |
| `tags_view` | bool | `true` | 0.1.0 |
| `templates` | bool | `true` | 0.1.0 |
| `unique_note` | bool | `true` | 0.1.0 |
| `word_count` | bool | `true` | 0.1.0 |
| `workspaces` | bool | `false` | 0.1.0 |

### [backlinks]

| Name | Type | Default | Since |
| --- | --- | --- | --- |
| `show_at_bottom` | bool | `false` | 0.1.0 |

### [canvas]

| Name | Type | Default | Since |
| --- | --- | --- | --- |
| `new_file_location` | enum(vault\|folder\|same_folder\|subfolder) | `vault` | 0.1.0 |
| `wheel` | enum(pan\|zoom) | `pan` | 0.1.0. Decided in 7b: the mouse wheel pans the canvas, or zooms it (those two). |
| `ctrl_drag` | enum(menu\|select) | `menu` | 0.1.0. Decided in 7b: dragging with Ctrl held shows a menu of what to create where it ends, or draws a box that selects the cards inside it. |
| `show_card_names` | enum(always\|selected\|never) | `always` | 0.1.0. Decided in 7b: the name bar above a card of a note or file is shown always, only on the selected card, or never. |
| `snap_to_grid` | bool | `true` | 0.1.0 |
| `snap_to_objects` | bool | `true` | 0.1.0 |
| `zoom_hide_threshold` | percent | `100` | 0.1.0 |

### [command_palette]

| Name | Type | Default | Since |
| --- | --- | --- | --- |
| `pinned` | list | empty (command ids) | 0.1.0 |

### [daily_notes]

| Name | Type | Default | Since |
| --- | --- | --- | --- |
| `date_format` | string | `YYYY-MM-DD` | 0.1.0 |
| `folder` | path | empty | 0.1.0 |
| `template` | path | empty | 0.1.0 |

### [file_recovery]

| Name | Type | Default | Since |
| --- | --- | --- | --- |
| `interval_minutes` | int | `5` | 0.1.0 |
| `history_days` | int | `7` | 0.1.0 |

### [importer]

| Name | Type | Default | Since |
| --- | --- | --- | --- |
| `folder` | string | `Imported` | 0.1.0 |
| `note_name` | string | `{{title}}` | 0.1.0 |
| `keep_folders` | bool | `true` | 0.1.0 |
| `template` | string | `` | 0.1.0 |

### [note_composer]

| Name | Type | Default | Since |
| --- | --- | --- | --- |
| `text_after_extract` | enum(link\|embed\|none) | `link` | 0.1.0. Decided in 7b: what replaces text moved into a new note: a link to it, an embed of it, or nothing. |
| `template` | path | empty | 0.1.0 |
| `confirm_merge` | bool | `true` | 0.1.0 |

### [page_preview]

One `ctrl_required_<place>` key per place, all `bool`.

| Name | Type | Default | Since |
| --- | --- | --- | --- |
| `ctrl_required_links_panels` | bool | `true` | 0.1.0 |
| `ctrl_required_reading_view` | bool | `false` | 0.1.0 |
| `ctrl_required_editing_view` | bool | `true` | 0.1.0 |
| `ctrl_required_tab_header` | bool | `true` | 0.1.0 |
| `ctrl_required_files` | bool | `true` | 0.1.0 |
| `ctrl_required_properties_view` | bool | `true` | 0.1.0 |
| `ctrl_required_bookmarks` | bool | `true` | 0.1.0 |
| `ctrl_required_outline` | bool | `true` | 0.1.0 |
| `ctrl_required_bases` | bool | `true` | 0.1.0 |
| `ctrl_required_graph` | bool | `true` | 0.1.0 |

### [quick_switcher]

Decided in 7b: the page has these two options and no others.

| Name | Type | Default | Since |
| --- | --- | --- | --- |
| `show_existing_only` | bool | `false` | 0.1.0 |
| `show_attachments` | bool | `true` | 0.1.0 |

### [templates]

| Name | Type | Default | Since |
| --- | --- | --- | --- |
| `folder` | path | empty | 0.1.0 |
| `date_format` | string | `YYYY-MM-DD` | 0.1.0 |
| `time_format` | string | `HH:mm` | 0.1.0 |

### [unique_note]

| Name | Type | Default | Since |
| --- | --- | --- | --- |
| `folder` | path | empty | 0.1.0 |
| `template` | path | empty | 0.1.0 |
| `prefix_format` | string | `YYYYMMDDHHmm` | 0.1.0 |

### [export_pdf]

| Name | Type | Default | Since |
| --- | --- | --- | --- |
| `page_size` | enum(A3\|A4\|A5\|Legal\|Letter\|Tabloid) | `A4` | 0.1.0 |
| `landscape` | bool | `false` | 0.1.0 |
| `margin` | enum(default\|minimal\|none) | `default` | 0.1.0 |
| `downscale_percent` | percent | `100` | 0.1.0 |
| `include_title` | bool | `false` | 0.1.0 |
| `page_numbers` | bool | `false` | 0.1.0 |

### [plugins]

| Name | Type | Default | Since |
| --- | --- | --- | --- |
| `allow` | bool | `false` | 0.1.0 |

### [keychain]

Reserved *(later)*. Secrets are never stored in `settings.ini`; they go in the OS credential store.

| Name | Type | Default | Since |
| --- | --- | --- | --- |

## hotkeys.ini

Plain text. Only changes from the built-in defaults are stored. One section, `[hotkeys]`, with one line per command that has been changed:

```
[hotkeys]
command.id = Mod+E, Ctrl+Shift+T
other.command =
```

- The key is a command id from the command registry (lowercase letters, digits, dots and hyphens).
- The value is a comma separated list of shortcuts; an empty value means the command has no shortcut ("Blank").
- A shortcut is modifiers joined with `+` and then a key: `Ctrl`, `Shift`, `Alt`, `Meta` and `Mod` (`Mod` is Ctrl on Windows and Linux and Cmd on macOS), then a key name such as `A`, `F5`, `Enter`, `Left`.
- Duplicates are allowed and are shown as conflicts in Settings.
- *Where.* `hotkeys.ini` is in the vault's `.exhaust` folder, next to `settings.ini` (with no vault open, in the OS config folder).
- *Key names.* A key is a letter, a digit, `F1` to `F12`, one of `Enter Tab Escape Space Backspace Delete Insert Home End PageUp PageDown Left Right Up Down Menu` (`Menu` is the key between the right Alt and Ctrl on many keyboards, added in W3), or one of `, . / ; ' [ ] \ - = ` + ` (a comma after a `+` is the key itself, so `Ctrl+,` and a list `Ctrl+,, Ctrl+K` both read right). Modifiers may come in any order and any case; `Mod` is Ctrl, or Cmd on macOS; `Option` is `Alt` and `Cmd` is `Meta`. Shortcuts are compared as chords, so `Shift+Ctrl+t` is `Ctrl+Shift+T`; Exhaust writes them in the canonical form `Ctrl+Alt+Shift+Meta+Key`.
- *What is stored.* A command's line replaces its defaults. A command whose list goes back to the defaults loses its line (only changes are kept). A line for an id this version does not know, a shortcut it cannot read, comments and other sections are kept exactly as they were.
- *macOS defaults.* Decided in 7c: on macOS a default written with `Ctrl` in the Commands table is `Cmd`, except the ones with `Tab`, `PageUp` or `PageDown`, which stay `Ctrl`; `Alt` is Option.
- *What runs.* A key press runs the first command that has its shortcut and can run now (its feature is on and its check passes); two commands with the same shortcut show as a conflict, in red, on the Hotkeys page.
- Since: 0.1.0 (7c).

## Commands

Every command in the command registry, read from the nine hotkeys screenshots (`screenshots/settings/hotkeys-1.png` to `hotkeys-9.png`). **Id** is Exhaust's id (`area.action`, lowercase, hyphens; commands with no area are `app.` or, for text-editing commands, `editor.`). **Default** is the shortcut shown in the screenshots for Windows and Linux; a blank means no default shortcut. **Editor** is *yes* for commands that act on the text at the cursor: those are exactly the commands the slash menu lists. The Editor column is Exhaust's own classification, not read from any screenshot. Since: 0.1.0 for every command.

The code's table of commands (`ex_command_table`) is generated from this table at build time (`tools/gen_tables.c`), so a command exists in the code only if it is listed here. A command is *declared* by this table and *bound* when the code that runs it exists; an unbound command, a command whose feature is switched off in `[features]`, and a command of a stub feature are not available (they are shown disabled, never hidden from the hotkeys screen). A command's feature is its area with hyphens turned into underscores (`daily-notes.` belongs to `daily_notes`), except `graph-view.` (`graph`) and `unique-note-creator.` (`unique_note`); `app.`, `editor.`, `table.` and `format-converter.` commands have no feature switch.

222 commands (203 read from the screenshots, one added for ISSUES 44 (*Graph view: Open graph view in the right sidebar*, since 0.1.0: the global graph, which the screenshots open only in the main area, as a tab of the right sidebar's group; an open graph tab moves there), one added in W3 (*Show context menu*: the menu of the text under the caret, for the keyboard; see *The context menu (W3)*), one added in W2 (*Show open tabs*: the list of every tab of the pane, for a pane whose strip cannot show them all), four added in 6a (*Canvas: Add text card*, *Add note or file...*, *Add group* and *Zoom to fit*; the screenshots list no commands for working inside a canvas), three added in 7e (*Workspaces: Save, Load and Manage workspace layout*; the screenshots list the feature but no command for it), two added in 5e (*Move the current tab to the right sidebar* and *to the main area*), one added for GitHub issue 2 (*Toggle main text view*, which collapses the main text view to its handle and brings it back), two added for sub-slice 3e and two for sub-slice 4c (*Random note: Open random note* and *Footnotes: Show footnotes*, which the Core plugins screenshots list as features but give no command for), one added in 6e-iii (*Slides: Start presentation*, the same), one added in 6e-v (*Importer: Open format importer*, the same), *Spelling: Add word to dictionary* and *Spelling: Replace with the next suggestion*, added in 3e because Exhaust had no context menu to pick a suggestion from; since W3 the context menu lists them, and the two commands stay for the keyboard). Left out on purpose: *Configure mobile Quick Action* (mobile is a non-goal), *Open sandbox vault* and *Show release notes* (Obsidian-specific), and *Copy Obsidian URL for current file*, which is renamed *Copy URL for current file*. Commands for stubbed features (Sync) are present and disabled; *Download attachments for current file* needs the network and is *(optional)*. Checked in 7c: the rows at the top and bottom of each of the nine screenshots are all in the table and in order, with nothing missing between two pages; the macOS defaults are the rule under *hotkeys.ini* above; the shortcuts shown may still be one person's settings rather than defaults.

| Id | Name | Default | Editor |
| --- | --- | --- | --- |
| `app.add-alias` | Add alias |  |  |
| `editor.add-cursor-above` | Add cursor above |  | yes |
| `editor.add-cursor-below` | Add cursor below |  | yes |
| `editor.add-embed` | Add embed |  | yes |
| `app.add-file-property` | Add file property | `Ctrl+;` |  |
| `editor.add-internal-link` | Add internal link |  | yes |
| `editor.add-tag` | Add tag |  | yes |
| `backlinks.open-backlinks-for-the-current-note` | Backlinks: Open backlinks for the current note |  |  |
| `backlinks.show-backlinks` | Backlinks: Show backlinks |  |  |
| `backlinks.toggle-backlinks-in-document` | Backlinks: Toggle backlinks in document |  |  |
| `bases.add-item` | Bases: Add item |  |  |
| `bases.add-view` | Bases: Add view |  |  |
| `bases.copy-table-to-clipboard` | Bases: Copy table to clipboard |  |  |
| `bases.create-new-base` | Bases: Create new base |  |  |
| `bases.insert-new-base` | Bases: Insert new base |  | yes |
| `bases.switch-view` | Bases: Switch view... |  |  |
| `bookmarks.bookmark-all-tabs` | Bookmarks: Bookmark all tabs... |  |  |
| `bookmarks.bookmark-block-under-cursor` | Bookmarks: Bookmark block under cursor... |  |  |
| `bookmarks.bookmark-current-search` | Bookmarks: Bookmark current search... |  |  |
| `bookmarks.bookmark-heading-under-cursor` | Bookmarks: Bookmark heading under cursor... |  |  |
| `bookmarks.bookmark` | Bookmarks: Bookmark... |  |  |
| `bookmarks.remove-bookmark-for-the-current-file` | Bookmarks: Remove bookmark for the current file |  |  |
| `bookmarks.show-bookmarks` | Bookmarks: Show bookmarks |  |  |
| `canvas.convert-to-file` | Canvas: Convert to file... |  |  |
| `canvas.create-new-canvas` | Canvas: Create new canvas |  |  |
| `canvas.export-as-image` | Canvas: Export as image |  |  |
| `canvas.jump-to-group` | Canvas: Jump to group |  |  |
| `canvas.add-text-card` | Canvas: Add text card |  |  |
| `canvas.add-note-card` | Canvas: Add note or file... |  |  |
| `canvas.add-group` | Canvas: Add group |  |  |
| `canvas.zoom-to-fit` | Canvas: Zoom to fit |  |  |
| `app.change-theme` | Change theme... |  |  |
| `app.change-vault` | Change vault... |  |  |
| `app.clear-file-properties` | Clear file properties |  |  |
| `editor.clear-formatting` | Clear formatting |  | yes |
| `app.close-all-other-tabs` | Close all other tabs |  |  |
| `app.close-current-tab` | Close current tab | `Ctrl+W` |  |
| `app.close-others-in-tab-group` | Close others in tab group |  |  |
| `app.close-this-tab-group` | Close this tab group |  |  |
| `app.close-window` | Close window | `Ctrl+Shift+W` |  |
| `command-palette.open-command-palette` | Command palette: Open command palette | `Ctrl+P` |  |
| `app.copy-current-file-path-from-system-root` | Copy current file path from system root |  |  |
| `app.copy-current-file-path-from-vault-folder` | Copy current file path from vault folder |  |  |
| `app.copy-url-for-current-file` | Copy URL for current file |  |  |
| `app.create-new-note` | Create new note | `Ctrl+N` |  |
| `app.create-new-note-in-current-tab` | Create new note in current tab |  |  |
| `app.create-note-to-the-right` | Create note to the right | `Ctrl+Shift+N` |  |
| `editor.cycle-bullet-checkbox` | Cycle bullet/checkbox |  | yes |
| `daily-notes.open-next-daily-note` | Daily notes: Open next daily note |  |  |
| `daily-notes.open-previous-daily-note` | Daily notes: Open previous daily note |  |  |
| `daily-notes.open-today-s-daily-note` | Daily notes: Open today's daily note |  |  |
| `app.decrease-font-size` | Decrease font size |  |  |
| `app.delete-current-file` | Delete current file |  |  |
| `editor.delete-paragraph` | Delete paragraph | `Ctrl+D` | yes |
| `app.download-attachments-for-current-file` | Download attachments for current file |  |  |
| `app.export-to-pdf` | Export to PDF... |  |  |
| `file-recovery.open-local-history` | File recovery: Open local history |  |  |
| `files.create-new-folder` | Files: Create new folder |  |  |
| `files.reveal-current-file-in-navigation` | Files: Reveal current file in navigation |  |  |
| `files.show-file-explorer` | Files: Show file explorer |  |  |
| `app.focus-on-last-note` | Focus on last note |  |  |
| `app.focus-on-tab-group-above` | Focus on tab group above |  |  |
| `app.focus-on-tab-group-below` | Focus on tab group below |  |  |
| `app.focus-on-tab-group-to-the-left` | Focus on tab group to the left |  |  |
| `app.focus-on-tab-group-to-the-right` | Focus on tab group to the right |  |  |
| `editor.fold-all-headings-and-lists` | Fold all headings and lists |  | yes |
| `editor.fold-less` | Fold less |  | yes |
| `editor.fold-more` | Fold more |  | yes |
| `app.follow-link-under-cursor` | Follow link under cursor | `Alt+Enter` |  |
| `format-converter.frontmatter-migration` | Format converter: Frontmatter migration |  |  |
| `app.go-to-last-tab` | Go to last tab | `Ctrl+9` |  |
| `app.go-to-next-tab` | Go to next tab | `Ctrl+Tab`, `Ctrl+PageDown` |  |
| `app.go-to-previous-tab` | Go to previous tab | `Ctrl+Shift+Tab`, `Ctrl+PageUp` |  |
| `app.go-to-tab-1` | Go to tab #1 | `Ctrl+1` |  |
| `app.go-to-tab-2` | Go to tab #2 | `Ctrl+2` |  |
| `app.go-to-tab-3` | Go to tab #3 | `Ctrl+3` |  |
| `app.go-to-tab-4` | Go to tab #4 | `Ctrl+4` |  |
| `app.go-to-tab-5` | Go to tab #5 | `Ctrl+5` |  |
| `app.go-to-tab-6` | Go to tab #6 | `Ctrl+6` |  |
| `app.go-to-tab-7` | Go to tab #7 | `Ctrl+7` |  |
| `app.go-to-tab-8` | Go to tab #8 | `Ctrl+8` |  |
| `graph-view.open-graph-view` | Graph view: Open graph view | `Ctrl+G` |  |
| `graph-view.open-graph-view-in-sidebar` | Graph view: Open graph view in the right sidebar |  |  |
| `graph-view.open-local-graph` | Graph view: Open local graph |  |  |
| `graph-view.start-graph-timelapse-animation` | Graph view: Start graph timelapse animation |  |  |
| `app.increase-font-size` | Increase font size |  |  |
| `importer.open-format-importer` | Importer: Open format importer |  |  |
| `editor.indent-list-item` | Indent list item |  | yes |
| `editor.insert-attachment` | Insert attachment |  | yes |
| `editor.insert-callout` | Insert callout |  | yes |
| `editor.insert-code-block` | Insert code block |  | yes |
| `editor.insert-footnote` | Insert footnote |  | yes |
| `editor.insert-horizontal-rule` | Insert horizontal rule |  | yes |
| `editor.insert-markdown-link` | Insert Markdown link | `Ctrl+K` | yes |
| `editor.insert-math-block` | Insert math block |  | yes |
| `editor.insert-table` | Insert table |  | yes |
| `app.make-a-copy-of-the-current-file` | Make a copy of the current file |  |  |
| `app.manage-vaults` | Manage vaults |  |  |
| `app.move-current-file-to-another-folder` | Move current file to another folder |  |  |
| `app.move-current-tab-to-new-window` | Move current tab to new window |  |  |
| `editor.move-line-down` | Move line down |  | yes |
| `editor.move-line-up` | Move line up |  | yes |
| `app.navigate-back` | Navigate back | `Ctrl+Alt+Left` |  |
| `app.navigate-forward` | Navigate forward | `Ctrl+Alt+Right` |  |
| `workspace.move-to-right-sidebar` | Move the current tab to the right sidebar |  |  |
| `workspace.move-to-main-area` | Move the current tab to the main area |  |  |
| `app.new-tab` | New tab | `Ctrl+T` |  |
| `app.new-window` | New window |  |  |
| `note-composer.extract-current-selection` | Note composer: Extract current selection... |  | yes |
| `note-composer.extract-this-heading` | Note composer: Extract this heading... |  | yes |
| `note-composer.merge-current-file-with-another-file` | Note composer: Merge current file with another file... |  |  |
| `app.open-current-tab-in-new-window` | Open current tab in new window |  |  |
| `app.open-file-from-outside-the-vault` | Open file from outside the vault... |  |  |
| `app.open-help` | Open help | `F1` |  |
| `app.open-in-default-app` | Open in default app |  |  |
| `app.open-link-under-cursor-in-new-tab` | Open link under cursor in new tab | `Ctrl+Enter` |  |
| `app.open-link-under-cursor-in-new-window` | Open link under cursor in new window | `Ctrl+Alt+Shift+Enter` |  |
| `app.open-link-under-cursor-to-the-right` | Open link under cursor to the right | `Ctrl+Alt+Enter` |  |
| `app.open-settings` | Open settings | `Ctrl+,` |  |
| `app.open-vault` | Open vault... |  |  |
| `outgoing-links.open-outgoing-links-for-the-current-file` | Outgoing links: Open outgoing links for the current file |  |  |
| `outgoing-links.show-outgoing-links` | Outgoing links: Show outgoing links |  |  |
| `outline.open-outline-of-the-current-file` | Outline: Open outline of the current file |  |  |
| `outline.show-outline` | Outline: Show outline |  |  |
| `random-note.open-random-note` | Random note: Open random note |  |  |
| `footnotes.show-footnotes` | Footnotes: Show footnotes |  |  |
| `properties-view.show-all-properties` | Properties view: Show all properties |  |  |
| `properties-view.show-file-properties` | Properties view: Show file properties |  |  |
| `quick-switcher.open-quick-switcher` | Quick switcher: Open quick switcher | `Ctrl+O` |  |
| `app.reload-app-without-saving` | Reload app without saving |  |  |
| `editor.remove-heading` | Remove heading |  | yes |
| `app.rename-file` | Rename file | `F2` |  |
| `editor.rename-this-heading` | Rename this heading... |  | yes |
| `app.reset-zoom` | Reset zoom | `Ctrl+0` |  |
| `app.save-current-file` | Save current file | `Ctrl+S` |  |
| `app.search-and-replace-in-current-file` | Search & replace in current file | `Ctrl+H` |  |
| `app.search-current-file` | Search current file | `Ctrl+F` |  |
| `search.search-in-all-files` | Search: Search in all files | `Ctrl+Shift+F` |  |
| `editor.set-as-heading-1` | Set as heading 1 |  | yes |
| `editor.set-as-heading-2` | Set as heading 2 |  | yes |
| `editor.set-as-heading-3` | Set as heading 3 |  | yes |
| `editor.set-as-heading-4` | Set as heading 4 |  | yes |
| `editor.set-as-heading-5` | Set as heading 5 |  | yes |
| `editor.set-as-heading-6` | Set as heading 6 |  | yes |
| `app.show-context-menu-under-cursor` | Show context menu under cursor |  |  |
| `app.show-context-menu` | Show context menu | `Shift+F10, Menu` |  |
| `app.show-debug-info` | Show debug info |  |  |
| `app.show-in-system-explorer` | Show in system explorer |  |  |
| `app.show-open-tabs` | Show open tabs |  |  |
| `app.show-trash` | Show trash |  |  |
| `slides.start-presentation` | Slides: Start presentation |  |  |
| `editor.spelling-add-word-to-dictionary` | Spelling: Add word to dictionary |  | yes |
| `editor.spelling-replace-with-suggestion` | Spelling: Replace with the next suggestion |  | yes |
| `app.split-down` | Split down |  |  |
| `app.split-right` | Split right |  |  |
| `sync.open-activity-log` | Sync: Open activity log |  |  |
| `sync.open-version-history-for-the-current-file` | Sync: Open version history for the current file |  |  |
| `sync.set-up-sync` | Sync: Set up Sync |  |  |
| `sync.show-sync-history` | Sync: Show Sync history |  |  |
| `table.add-column-to-the-left` | Table: Add column to the left |  | yes |
| `table.add-column-to-the-right` | Table: Add column to the right |  | yes |
| `table.add-row-above` | Table: Add row above |  | yes |
| `table.add-row-below` | Table: Add row below |  | yes |
| `table.align-center` | Table: Align center |  | yes |
| `table.align-left` | Table: Align left |  | yes |
| `table.align-right` | Table: Align right |  | yes |
| `table.delete-column` | Table: Delete column |  | yes |
| `table.delete-row` | Table: Delete row |  | yes |
| `table.duplicate-column` | Table: Duplicate column |  | yes |
| `table.duplicate-row` | Table: Duplicate row |  | yes |
| `table.move-column-left` | Table: Move column left |  | yes |
| `table.move-column-right` | Table: Move column right |  | yes |
| `table.move-row-down` | Table: Move row down |  | yes |
| `table.move-row-up` | Table: Move row up |  | yes |
| `tags-view.show-tags` | Tags view: Show tags |  |  |
| `templates.insert-current-date` | Templates: Insert current date |  | yes |
| `templates.insert-current-time` | Templates: Insert current time |  | yes |
| `templates.insert-template` | Templates: Insert template |  | yes |
| `editor.toggle-blockquote` | Toggle blockquote |  | yes |
| `editor.toggle-blue-highlight` | Toggle blue highlight |  | yes |
| `editor.toggle-bold` | Toggle bold | `Ctrl+B` | yes |
| `editor.toggle-bullet-list` | Toggle bullet list |  | yes |
| `editor.toggle-checkbox-status` | Toggle checkbox status | `Ctrl+L` | yes |
| `editor.toggle-code` | Toggle code |  | yes |
| `editor.toggle-comment` | Toggle comment | `Ctrl+/` | yes |
| `app.toggle-default-mode-for-new-tabs` | Toggle default mode for new tabs |  |  |
| `editor.toggle-fold-on-the-current-line` | Toggle fold on the current line |  | yes |
| `app.toggle-fold-properties-in-current-file` | Toggle fold properties in current file |  |  |
| `editor.toggle-green-highlight` | Toggle green highlight |  | yes |
| `editor.toggle-heading` | Toggle heading |  | yes |
| `editor.toggle-highlight` | Toggle highlight |  | yes |
| `editor.toggle-inline-math` | Toggle inline math |  | yes |
| `editor.toggle-italic` | Toggle italic | `Ctrl+I` | yes |
| `app.toggle-left-sidebar` | Toggle left sidebar |  |  |
| `app.toggle-light-dark-mode` | Toggle light/dark mode |  |  |
| `app.toggle-line-numbers` | Toggle line numbers |  |  |
| `app.toggle-live-preview-source-mode` | Toggle Live Preview/Source mode |  |  |
| `editor.toggle-numbered-list` | Toggle numbered list |  | yes |
| `app.toggle-main-text-view` | Toggle main text view |  |  |
| `editor.toggle-orange-highlight` | Toggle orange highlight |  | yes |
| `app.toggle-pin` | Toggle pin |  |  |
| `editor.toggle-purple-highlight` | Toggle purple highlight |  | yes |
| `app.toggle-readable-line-length` | Toggle readable line length |  |  |
| `app.toggle-reading-view` | Toggle reading view | `Ctrl+E` |  |
| `editor.toggle-red-highlight` | Toggle red highlight |  | yes |
| `app.toggle-ribbon` | Toggle ribbon |  |  |
| `app.toggle-right-sidebar` | Toggle right sidebar |  |  |
| `app.toggle-spellcheck` | Toggle spellcheck |  |  |
| `app.toggle-stacked-tabs` | Toggle stacked tabs |  |  |
| `editor.toggle-strikethrough` | Toggle strikethrough |  | yes |
| `app.toggle-window-always-on-top` | Toggle window always on top |  |  |
| `editor.toggle-yellow-highlight` | Toggle yellow highlight |  | yes |
| `app.undo-close-tab` | Undo close tab | `Ctrl+Shift+T` |  |
| `editor.unfold-all-headings-and-lists` | Unfold all headings and lists |  | yes |
| `editor.unindent-list-item` | Unindent list item |  | yes |
| `unique-note-creator.add-unique-internal-link` | Unique note creator: Add unique internal link |  | yes |
| `unique-note-creator.create-new-unique-note` | Unique note creator: Create new unique note |  |  |
| `workspaces.save-workspace-layout` | Workspaces: Save workspace layout |  |  |
| `workspaces.load-workspace-layout` | Workspaces: Load workspace layout |  |  |
| `workspaces.manage-workspace-layouts` | Workspaces: Manage workspace layouts |  |  |
| `app.zoom-in` | Zoom in | `Ctrl+=, Ctrl++` |  |
| `app.zoom-out` | Zoom out | `Ctrl+-` |  |

## workspaces.ini

*Rewritten in 7e* (the earlier table of `left_visible`, `tab.<n>` and so on could not hold splits, and nothing had used it). Plain text, in `.exhaust`, written by the Workspaces feature (`[features] workspaces`, off by default) and by hand if you like. A **layout** is saved under a name: the panes of the main window as they are in the session file (see *Layout tree*), without the window's position, the graph's options or the search text, which are not part of a layout.

The file has one section `[workspace.<name>]` for each layout and, for each, the sections of the session file under the same name, written `[workspace.<name>/<section>]` (for example `[workspace.Writing/tab.3]`):

| Name | Type | Default | Since |
| --- | --- | --- | --- |
| `[workspace.<name>]` `saved` | int (Unix seconds) | the time it was saved | 0.1.0 (7e) |
| `[workspace.<name>/layout]` | the keys of the session file's `[layout]` | | 0.1.0 (7e). `left_visible`, `right_visible`, `left_width`, `right_width`, `open_panels`, `right_group`, `active_group`, `active_tab` |
| `[workspace.<name>/window.<n>]`, `/split.<id>`, `/group.<id>`, `/tab.<id>` | the keys of the same sections of the session file | | 0.1.0 (7e). A window's `x`, `y`, `width`, `height` and `maximized` are not saved |

A **name** is 1 to 60 bytes of UTF-8 with no control character and none of `[`, `]` and `/`, and does not start or end with a space; two names that differ only in the case of ASCII letters are the same name. *Save* with a name that is taken asks before it replaces the layout. *Load* replaces the main window's panes with the layout: tabs of notes that no longer exist are dropped, pop-out windows in the layout open as windows (7g), the left and right sidebars take the layout's widths and panels, and nothing is written to any note (an open note keeps its unsaved text; its tab only goes away). A layout that cannot be read is skipped and the rest of the file is kept; unknown sections and keys are kept and written back. The file is read once at launch and written, atomically, by a worker thread after every change; it is Exhaust's file, so comments you add by hand are not kept when it is written.

Commands (declared in the Commands table, gated by the `workspaces` feature): `workspaces.save-workspace-layout` asks for a name; `workspaces.load-workspace-layout` lists the names; `workspaces.manage-workspace-layouts` lists them and offers *Replace with the current layout* and *Delete*.

## Journal and session state

Exhaust saves continuously (see the README's Saving). Two things make that safe: the **recovery journal**, which holds every edit that is not yet in a note file (crash safety), and the **session state**, which holds what was open (restore on launch). Both are user data: never delete them except after the text is safely in the note file, and never rebuild them from scratch. File recovery snapshots (history of saved versions) are separate and live in the file recovery store (see slice 7e).

### Where they live

In the OS local-data folder, keyed by vault, **not** in the OS cache folder (the OS may clear a cache) and **not** inside the vault (sync tools would copy them between devices). The folder for a vault is `<local-data>/Exhaust/vaults/<vault-id>/`:

| OS | `<local-data>` |
| --- | --- |
| Linux | `$XDG_DATA_HOME`, or `~/.local/share` when unset |
| Windows | `%LOCALAPPDATA%` (not `%APPDATA%`, which roams) |
| macOS | `~/Library/Application Support` |

`<vault-id>` is the first 32 hexadecimal digits of the SHA-256 of the vault's canonical absolute path (symbolic links resolved). The search index and other caches use the same id under the OS cache folder. *TODO-verify*: whether SDL3's preferences-folder function returns these folders on all three OSes (on Windows it uses the roaming folder); the platform layer should compute the folders itself.

### Journal file

`journal/<n>.jrn` in the vault's folder, binary, little-endian, append-only. A new file starts after 64 MB or at launch.

| Field | Type | Meaning |
| --- | --- | --- |
| magic | 4 bytes | `EXJ1` |
| version | u32 | `1` |

Then records until the end of the file. Each record:

| Field | Type | Meaning |
| --- | --- | --- |
| length | u32 | bytes in the record after this field |
| type | u8 | `B` base, `E` edit, `S` saved |
| timestamp | u64 | milliseconds since the Unix epoch |
| path_length | u16 | length of the path in bytes |
| path | bytes | vault-relative path, UTF-8, with `/` separators |
| offset | u64 | byte offset of the edit in the note's text as Exhaust edits it: the byte-order mark removed and, for a file that uses CRLF throughout, line breaks as a single LF (edit records) |
| removed | u64 | number of bytes removed at the offset (edit records) |
| inserted_length | u32 | number of bytes inserted (edit records) |
| inserted | bytes | the inserted text, UTF-8 (edit records) |
| base_size, base_hash | u64, 16 bytes | size and the first 16 bytes of the SHA-256 of the file as saved, written when a file is opened (base records) and after every successful save (saved records) |
| checksum | u32 | CRC-32 of the record from `type` to the last field before the checksum |

Rules:
- A record with a bad checksum, or a short record at the end of the file (a power cut in mid-write), ends replay at that point; everything before it is replayed.
- A record whose type is not `B`, `E` or `S` and whose checksum is right (a newer version's record, of any layout) is skipped; the records after it are read. Replay checks that every edit fits before it applies one: a journal that does not belong to the text is refused and the text is left as it was.
- Replay applies the edits since the last saved record for a path onto the file as it is on disk. If the file's size and hash no longer match the last base or saved record, the conflict banner appears and both versions are kept.
- After an atomic save succeeds, a saved record is appended. Records before the last saved record for a path may then be removed when a journal file is compacted. Nothing is removed before its saved record exists.
- Since: 0.1.0, frozen after release.

### Session state file

`session.ini` in the same folder, plain text, INI style, rewritten atomically on every change (write-through). It is separate from `workspaces.ini`, which holds layouts you saved by name. Only Exhaust writes it, so a value is read as it is written: ` #` in a value (a tab's name, a graph query, an open panel) is part of the value, not the start of a comment. The path of a tab and the path and view of a history entry are written with `%`, `|`, control characters and a space at either end as `%XX` (a history entry is `path|view|line|column|scroll`).

| Name | Type | Default | Since |
| --- | --- | --- | --- |
| `[session]` `version` | int | `1` | 0.1.0 |
| `[window.<n>]` `x`, `y`, `width`, `height` | int | the last position and size | 0.1.0 |
| `[window.<n>]` `maximized` | bool | `false` | 0.1.0 |
| `[window.<n>]` `placed` | bool | `false` | 0.1.0 (2026-12-11, ISSUES 52). The window's `x`, `y`, `width`, `height` and `maximized` were recorded from the real window. For the main window: the vault opens it again at that place and size (the system's place when the middle is on no screen; maximized again when it was); without it (a session written before) the main window opens at `[appearance] window_width` by `window_height`. Written only when true. |
| `[layout]` `left_visible`, `right_visible` | bool | `true` | 0.1.0 |
| `[layout]` `left_width`, `right_width` | int (pixels at 100% zoom, kept between 120 and 1200) | `260`, `300` | 0.1.0 |
| `[layout]` `open_panels` | list of `left:<name>` or `right:<name>` | empty | 0.1.0 |
| `[layout]` `right_group` | int | none | 0.1.0 (5e). The id of the group of tabs the right sidebar holds (notes, a graph): its `[group.<id>]` section and the `[tab.<id>]` sections whose `group` is that id belong to it. The sidebar shows its tabs when it has some and the panels otherwise, or when the user pressed a view button of the sidebar's strip; the group has no window and no parent, and is never split. |
| `[layout]` `active_tab` | int | empty (the active tab of the active group; written for readers, the group's own `active` is what is restored) | 0.1.0 |
| `[layout]` `active_group` | int | the first group of the main window | 0.1.0 (added with 2c) |
| `[tab.<id>]` `path`, `view`, `mode` | string | required | 0.1.0 |
| `[tab.<id>]` `pinned`, `stacked` | bool | `false` | 0.1.0 |
| `[tab.<id>]` `group` | int | `0` (the split it is in) | 0.1.0 |
| `[tab.<id>]` `cursor_line`, `cursor_column` | int | `0` | 0.1.0; `cursor_line` counts from 0, `cursor_column` is the byte offset in that line (from 0); both are clamped to the text on restore and never land inside a character |
| `[tab.<id>]` `scroll_y` | float (pixels at 100% zoom, one decimal) | `0` | 0.1.0 |
| `[tab.<id>]` `folds` | list of whole numbers, separated by spaces | empty | 0.1.0 (W9). The header lines (counted from 0, as `cursor_line`) of the headings and list items that are folded in the tab's editor. At most 1000 numbers; a number that names no foldable header when the editor is made is ignored. See *View state that stays (W9)*. |
| `[tab.<id>]` `fold_keys` | list of words of 8 lower-case hex digits, separated by spaces | empty | 0.1.0 (ISSUES 120 e). One word for each number of `folds`, in the same order: the FNV-1a hash (32 bits) of that header line's text without its line break and trailing blanks. When the line of `folds` no longer holds that text, the header whose text has the hash (the nearest to the saved line) is folded instead; a hash that no header has falls back to the line. Written only with `folds`; a count that differs from `folds` is ignored (the numbers alone are used, as before). See *View state that stays (W9)*. |
| `[tab.<id>]` `callouts` | list of words, separated by spaces | empty | 0.1.0 (W9). The fold state the reader gave callouts in the tab's reading view: a word is `c` (shut) or `o` (open) and 16 lower-case hexadecimal digits, the callout's key. At most 256, the newest last. See *View state that stays (W9)*. |
| `[tab.<id>]` `reading_scroll` | float (pixels at 100% zoom, one decimal) | `0` (not written) | 0.1.0 (ISSUES 120 i). Where the tab's **reading view** was scrolled to: the editor's `scroll_y` is another place (a mode switch must not carry one into the other). Applied once, after the first layout of the page that has room to scroll (a page whose height is not known yet cannot be scrolled); a number that is not finite or is negative is 0, and one past the end is clamped to the end. Written only when above 0. |
| `[graph]` `open` | bool | the last state | 0.1.0; 5a: that a graph tab is open (as a tab with view `graph`); pan and zoom are not saved |
| `[graph]` `local_depth` | int 1 to 5 | `1` | 0.1.0 (5c). How many links away from the open note the local graph reaches (a link either way counts). Used by tabs with view `localgraph`; the local graph also uses the filters, groups, forces and display options above. |
| `[tab.<id>]` `view` = `localgraph` | string | | 0.1.0 (5c). The local graph tab (`graph-view.open-local-graph`): the open note and the notes within `local_depth` links of it, following whichever note is open in another tab. `path` is empty. |
| `[graph]` `search` | string | empty | 0.1.0 (5b). Filter: a query in the search language of the README (terms, `path:`, `file:`, `tag:`, `[property:value]`); only the notes it finds stay in the graph, with the attachments and unresolved names they link to. At most 200 bytes. |
| `[graph]` `show_orphans` | bool | `true` | 0.1.0 (5b). Off removes the nodes that no edge touches (after the other filters). |
| `[graph]` `show_unresolved` | bool | `true` | 0.1.0 (5b). Off removes the nodes for names no note answers to. |
| `[graph]` `show_attachments` | bool | `true` | 0.1.0 (5b). Off removes the nodes for files that are not notes. (5a showed them always; Obsidian's default is off, ours stays on so a graph does not change under a user.) |
| `[graph]` `group_1_query` .. `group_6_query` | string | empty | 0.1.0 (5b). A group colours the nodes of the notes its query finds (same language as `search`; at most 200 bytes). A node in several groups takes the lowest number. An empty query is no group. |
| `[graph]` `group_1_color` .. `group_6_color` | int 0 to 5 | `n - 1` | 0.1.0 (5b). The colour slot of the group: 0 `colors.accent`, 1 `colors.success`, 2 `colors.warning`, 3 `colors.error`, 4 `colors.tag`, 5 `colors.link` (existing theme tokens; no new token). |
| `[graph]` `center_force` | float 0 to 1 | `0.3` | 0.1.0 (5b). The pull of every node to the middle (a force of `center_force * 0.05` of the distance, times the temperature). |
| `[graph]` `repel_force` | float 0 to 20 | `10` | 0.1.0 (5b). The push between nodes: the charge is `-3 * repel_force` (10 gives the 5a value, -30). |
| `[graph]` `link_force` | float 0 to 1 | `1` | 0.1.0 (5b). The spring's strength. Since 5g the strength is this value **to the fifth power** times 5a's value (1 gives 5a's picture; 0.5 a thirty-second of it; 0 no links): a spring's pull is balanced by the repulsion, so the length of a link changes with the logarithm of the strength, and a straight scale showed nothing over most of the slider. The stored value is unchanged, so older files read the same. |
| `[graph]` `link_distance` | float 10 to 200 | `30` | 0.1.0 (5b). The spring's length, in layout units. |
| `[graph]` `arrows` | bool | `false` | 0.1.0 (5b). An arrow head on every line, at the note that is linked to. |
| `[graph]` `text_fade` | float -3 to 3 | `0` | 0.1.0 (5b). Labels appear above a zoom of `0.9 * 2^text_fade` (a higher value needs more zoom, so fewer labels). |
| `[graph]` `node_size` | float 0.3 to 3 | `1` | 0.1.0 (5b). A multiple of the circle's radius. |
| `[graph]` `text_size` | float 0.5 to 3 | `1` | 0.1.0 (5g). A multiple of the size of the labels, on top of the growth with the zoom (see Graph view zoom and dragging). |
| `[graph]` `link_thickness` | float 0.3 to 4 | `1` | 0.1.0 (5b). A multiple of the line's width. |
| `[search]` `text` | string | empty | 0.1.0 |
| `[canvas]` `view.<path>` | string `x y zoom` | none | 0.1.0 (6a). The view of the canvas open at `<path>` (the path from the vault, with `=` and `%` written as `%3D` and `%25`): the canvas point in the middle of the pane (whole numbers) and the zoom (0.02 to 6, three decimals). Written now and then while a canvas is open and read when its tab is made; a value that is not three finite numbers in range is ignored and the canvas is fitted to the pane. |

**Graph view zoom and dragging (5g).** *Zoom* runs from 0.01 to 200 pixels per layout unit (5a stopped at 8). A node's circle grows as the square root of the zoom between 0.7 and the zoom's own square root (5a capped the growth at 1.8 times), so the circles keep growing when you zoom in. A label appears at the zoom set by `text_fade` and, past it, grows as the square root of the zoom over that zoom, in steps of a quarter octave (so the glyph cache stays small), up to 6 times its size and times `text_size`; the width a label may take grows with it. *Dragging.* Pressing on a node and moving the pointer more than 5 pixels drags it (a press that does not move is a click that opens the note; a press on empty space pans). The node is pulled towards the pointer by a spring, not pinned to it: while it is dragged the layout keeps running at a temperature of at least 0.25 and its links, the repulsion and the pull to the middle still act on it, so it follows the pointer most of the way and a node dragged far from its links is held back by them. When released the layout is warmed to 0.3 and the node settles where the forces hold it (a place the forces accept stays; one they do not is pulled back into its cluster). `Alt+Left/Right/Up/Down` on the selected node pulls it 40 pixels that way for 0.4 s. Dragging changes the view of the graph only, never a note or any file.

**Graph view keys (5c).** With the graph focused (click it, or Tab): `Left Right Up Down` pan; `+` `-` zoom and `0` or `Home` fit; `Shift+Left/Right/Up/Down` select the nearest node in that direction (from the selected one, or the node nearest the middle); `Page Down` and `Page Up` select the next and previous node; `Enter` opens the selected node, `Ctrl+Enter` (`Cmd+Enter` on a Mac) in a new tab; `m` opens the node's menu at the node; `p` shows the page preview of the node (`Escape` closes it, and a second `Escape` clears the selection); `a` starts or stops the animation; `g` opens or closes the gear panel; `[` and `]` change the depth of a local graph; `Escape` clears the selection. The gear and the wand are buttons: `Tab` reaches them. The wand starts the animation: the notes appear in the order they were created (`files.ctime`; a note whose ctime is unknown counts as the oldest), a name or file that is not a note appears with the first note that links to it, over about ten seconds, and the animation ends when all are shown or when it is stopped.

**Layout tree (added with sub-slice 2c, since 0.1.0).** The window's panes form a tree of *groups* (a strip of tabs with one active tab) and *splits* (a row or a column of groups and splits). Ids are positive integers, written in values as `g<id>` for a group and `s<id>` for a split.

| Name | Type | Default | Meaning |
| --- | --- | --- | --- |
| `[window.<n>]` `main` | bool | `false` | exactly one window is the main window; the others are pop-out windows |
| `[window.<n>]` `root` | node | required | the top of the window's layout tree, for example `s1` |
| `[split.<id>]` `direction` | enum(horizontal\|vertical) | `horizontal` | `horizontal` places the children side by side, `vertical` stacks them |
| `[split.<id>]` `children` | list of nodes | required | in order, at least two |
| `[split.<id>]` `ratios` | list of float | equal shares | one share for each child; they are normalized when read |
| `[group.<id>]` `tabs` | list of ints | empty | tab ids in display order (pinned tabs come first) |
| `[group.<id>]` `active` | int | the first tab | id of the active tab |
| `[group.<id>]` `history_pos` | int | `-1` (no history) | 0.1.0 (5d). The index of the place the pane shows now in its history (the pane's list of places, newest last, at most 50). Back and forward move it. |
| `[group.<id>]` `history_<n>` | string | none | 0.1.0 (5d). Place `n` (from 0): `path\|view\|cursor_line\|cursor_column\|scroll_y`, the path from the vault (empty for a graph), the view (`note`, `graph`, `localgraph`, ...), and where the note's cursor and scroll were when the pane left it; *since 2026-12-11 (ISSUES 120 f)* two more fields, `|folds|fold_keys` (as the tab's `folds` and `fold_keys`), when the note had folds, so back and forward bring them back with the note (an older version reads the five fields and ignores the rest; an entry of five fields has no folds). A place whose note is gone is skipped by back and forward and dropped from the list. A value that does not parse is ignored. |
| `[group.<id>]` `linked` | list of groups | empty | linked panes follow each other: opening a note in one opens it in the others |
| `[tab.<id>]` `group` | int | required | the group the tab is in (replaces the earlier "the split it is in") |

A file without a layout tree (an older session file) opens as one group holding all its tabs. Unknown sections and keys are kept.

Settings changes are not stored here: they are written to `settings.ini` at once (see slice 2d). Unknown keys are kept and written back unchanged.

## themes/*.theme

A plain text file in `.exhaust/themes` (per vault) or the global config folder. INI style, `#` comments.

```
[theme]
name = My theme
author = Someone
base = dark          # light or dark: the built-in theme that supplies missing values

[colors]
accent = #8167eb

[fonts]
text = Atkinson Hyperlegible

[sizes]
radius = 6
```

Sections: `[theme]` (name, author, base), `[colors]`, `[fonts]`, `[sizes]`. Any token not set comes from `base`. Values: colors as `#rrggbb` or `#rrggbbaa`, fonts as a font family name, sizes as integers in pixels at 100% zoom.

### Palette

The built-in color values. **Exhaust Dark** takes its values from the colors measured in `screenshots/` (the navy background, the lilac text, the purple accent); the screenshots' graph colors come from the second, neutral-grey screenshot set. **Exhaust Light**, **Exhaust High Contrast Dark** and **Exhaust High Contrast Light** are not in any screenshot: their values are derived here by hand and are Exhaust's own choices. Every text pair was checked against WCAG contrast: 4.5:1 (normal text) for Dark and Light, 7:1 for the high contrast themes; `text_faint`, `link_unresolved` and `accent` are held to 3:1 because they are for hints and controls. Alpha is the last two hex digits.

| Token | Dark | Light | High contrast dark | High contrast light | Source |
| --- | --- | --- | --- | --- | --- |
| `colors.background` | `#1e1f2d` | `#f7f8fc` | `#000000` | `#ffffff` | Dark measured; others derived |
| `colors.background_alt` | `#181924` | `#eceef6` | `#000000` | `#ffffff` | Dark measured; others derived |
| `colors.surface` | `#181924` | `#ffffff` | `#0b0b14` | `#ffffff` | Dark measured; others derived |
| `colors.surface_hover` | `#2b2d3c` | `#e3e6f2` | `#1c1c2e` | `#e8e8f4` | Dark measured; others derived |
| `colors.border` | `#323343` | `#cfd3e4` | `#ffffff` | `#000000` | Dark measured; others derived |
| `colors.text` | `#cad1f2` | `#1e1f2d` | `#ffffff` | `#000000` | Dark measured; others derived |
| `colors.text_muted` | `#9196b1` | `#4b4f6b` | `#e6e8ff` | `#1a1a2e` | Dark measured; others derived |
| `colors.text_faint` | `#7f839b` | `#5d6180` | `#c8cbe8` | `#3a3a52` | Dark measured; others derived |
| `colors.accent` | `#8167eb` | `#5b3fd1` | `#b6a5ff` | `#3a1fb0` | Dark measured; others derived |
| `colors.accent_hover` | `#9580f0` | `#4a2fb8` | `#d0c4ff` | `#2a1090` | derived |
| `colors.link` | `#a191f2` | `#4a35c4` | `#c9bdff` | `#2a10a0` | Dark measured; others derived |
| `colors.link_unresolved` | `#796eb2` | `#7a6fb8` | `#a99fe0` | `#5a4a9a` | Dark measured; others derived |
| `colors.selection` | `#8167eb59` | `#5b3fd140` | `#b6a5ff80` | `#3a1fb040` | derived |
| `colors.cursor` | `#cad1f2` | `#1e1f2d` | `#ffffff` | `#000000` | Dark measured; others derived |
| `colors.highlight` | `#e8b58d40` | `#e8a16466` | `#ffd23f80` | `#ffd23f99` | derived |
| `colors.error` | `#dc91a8` | `#b3304f` | `#ff9fb8` | `#a0002a` | Dark measured; others derived |
| `colors.warning` | `#e8b58d` | `#9a5a10` | `#ffc78f` | `#7a3f00` | Dark measured; others derived |
| `colors.success` | `#a6d9a0` | `#2e7d32` | `#9dffb0` | `#00602a` | derived |
| `colors.code_background` | `#181924` | `#eceef6` | `#0b0b14` | `#f0f0f8` | Dark measured; others derived |
| `colors.code_text` | `#cad1f2` | `#1e1f2d` | `#ffffff` | `#000000` | Dark measured; others derived |
| `colors.tag` | `#a191f2` | `#4a35c4` | `#c9bdff` | `#2a10a0` | follows link |
| `colors.graph_node` | `#aaaab2` | `#6b6e86` | `#ffffff` | `#000000` | Dark measured; others derived |
| `colors.graph_node_unresolved` | `#414141` | `#c4c7d8` | `#8a8a9a` | `#8a8a9a` | Dark measured; others derived |
| `colors.graph_link` | `#3f3f3f` | `#c4c7d8` | `#9a9ab0` | `#6a6a80` | Dark measured; others derived |
| `colors.graph_focus` | `#a190ea` | `#5b3fd1` | `#d0c4ff` | `#2a1090` | Dark measured; others derived |
| `colors.canvas_grid` | `#323343` | `#dfe2ee` | `#4a4a60` | `#c8c8d8` | follows border |
| `colors.callout_note` | `#89a4f2` | `#3556c8` | `#a9c0ff` | `#1a3a9a` | derived |
| `colors.callout_abstract` | `#7fc8e8` | `#1d7a99` | `#9fe0ff` | `#005a78` | derived |
| `colors.callout_info` | `#7fb5f2` | `#2a6fc0` | `#9fd0ff` | `#0a4a98` | derived |
| `colors.callout_todo` | `#7fb5f2` | `#2a6fc0` | `#9fd0ff` | `#0a4a98` | derived |
| `colors.callout_tip` | `#7fe0d0` | `#14766a` | `#9ff5e8` | `#005548` | derived |
| `colors.callout_success` | `#a6d9a0` | `#2e7d32` | `#9dffb0` | `#00602a` | derived |
| `colors.callout_question` | `#e8d27f` | `#8a6d00` | `#fff09f` | `#6a5200` | derived |
| `colors.callout_warning` | `#e8b58d` | `#9a5a10` | `#ffc78f` | `#7a3f00` | derived |
| `colors.callout_failure` | `#dc91a8` | `#b3304f` | `#ff9fb8` | `#a0002a` | derived |
| `colors.callout_danger` | `#e87f8f` | `#b01f3a` | `#ff9fa8` | `#900020` | derived |
| `colors.callout_bug` | `#e87fb0` | `#b01f6a` | `#ff9fd0` | `#900050` | derived |
| `colors.callout_example` | `#b99ff2` | `#6a40c0` | `#d0baff` | `#4a1a98` | derived |
| `colors.callout_quote` | `#9196b1` | `#5d6180` | `#c8cbe8` | `#3a3a52` | derived |
| `colors.tooltip_background` | `#4b4c54` | `#5a5b63` | `#3a3a3a` | `#262626` | the grey box of a tooltip |
| `colors.tooltip_text` | `#f0f0f2` | `#f4f4f6` | `#ffffff` | `#ffffff` | the white-grey text of a tooltip |

In Dark, `background_alt`, `surface` and `code_background` share the darker `#181924` (cards, inputs and the title strip), and `background` is the lighter `#1e1f2d`. These values replace "from the built-in theme" in the token table below; a theme file overrides any of them.

### Theme tokens

| Name | Type | Default | Since |
| --- | --- | --- | --- |
| `colors.background` | color | see Palette | 0.1.0 |
| `colors.background_alt` | color | see Palette | 0.1.0 |
| `colors.surface` | color | see Palette | 0.1.0 |
| `colors.surface_hover` | color | see Palette | 0.1.0 |
| `colors.border` | color | see Palette | 0.1.0 |
| `colors.text` | color | see Palette | 0.1.0 |
| `colors.text_muted` | color | see Palette | 0.1.0 |
| `colors.text_faint` | color | see Palette | 0.1.0 |
| `colors.accent` | color | see Palette | 0.1.0 |
| `colors.accent_hover` | color | see Palette | 0.1.0 |
| `colors.link` | color | see Palette | 0.1.0 |
| `colors.link_unresolved` | color | see Palette | 0.1.0 |
| `colors.selection` | color | see Palette | 0.1.0 |
| `colors.cursor` | color | see Palette | 0.1.0 |
| `colors.highlight` | color | see Palette | 0.1.0 |
| `colors.error` | color | see Palette | 0.1.0 |
| `colors.warning` | color | see Palette | 0.1.0 |
| `colors.success` | color | see Palette | 0.1.0 |
| `colors.code_background` | color | see Palette | 0.1.0 |
| `colors.code_text` | color | see Palette | 0.1.0 |
| `colors.tag` | color | see Palette | 0.1.0 |
| `colors.graph_node` | color | see Palette | 0.1.0 |
| `colors.graph_node_unresolved` | color | see Palette | 0.1.0 |
| `colors.graph_link` | color | see Palette | 0.1.0 |
| `colors.graph_focus` | color | see Palette | 0.1.0 |
| `colors.canvas_grid` | color | see Palette | 0.1.0 |
| `colors.callout_note` | color | see Palette | 0.1.0 |
| `colors.callout_abstract` | color | see Palette | 0.1.0 |
| `colors.callout_info` | color | see Palette | 0.1.0 |
| `colors.callout_todo` | color | see Palette | 0.1.0 |
| `colors.callout_tip` | color | see Palette | 0.1.0 |
| `colors.callout_success` | color | see Palette | 0.1.0 |
| `colors.callout_question` | color | see Palette | 0.1.0 |
| `colors.callout_warning` | color | see Palette | 0.1.0 |
| `colors.callout_failure` | color | see Palette | 0.1.0 |
| `colors.callout_danger` | color | see Palette | 0.1.0 |
| `colors.callout_bug` | color | see Palette | 0.1.0 |
| `colors.callout_example` | color | see Palette | 0.1.0 |
| `colors.callout_quote` | color | see Palette | 0.1.0 |
| `colors.tooltip_background` | color | see Palette | 0.1.0 (since the tooltips: a theme without it takes its base theme's) |
| `colors.tooltip_text` | color | see Palette | 0.1.0 (as above) |
| `fonts.interface` | string | see `settings.ini` | 0.1.0. Used since W7 when `font_interface` is not written in a settings file (see *Fonts (W7)*). |
| `fonts.text` | string | see `settings.ini` | 0.1.0. As above, for `font_text`. |
| `fonts.mono` | string | see `settings.ini` | 0.1.0. As above, for `font_mono`. |
| `sizes.radius` | int | `6` | 0.1.0 |
| `sizes.radius_large` | int | `12` | 0.1.0 |
| `sizes.spacing` | int | `8` | 0.1.0 |
| `sizes.border_width` | int | `1` | 0.1.0 |
| `sizes.ribbon_width` | int | `44` | 0.1.0 |
| `sizes.tab_height` | int | `36` | 0.1.0 |
| `sizes.line_height` | percent | `150` (of the text size) | 0.1.0 |

### Loading themes and snippets (7d)

*Since 0.1.0.* The theme in use is built from the settings in this order, each step replacing only what it sets:
1. the built-in theme of the colour scheme: `[appearance] color_scheme` is `dark`, `light`, or `system` (what the operating system says);
2. the theme file named by `[appearance] theme` (`exhaust` or empty: none). A theme file is found by its `[theme] name` or, without one, its file name without `.theme`, in `<vault>/.exhaust/themes` and then the global `themes` folder; a vault file hides a global one with the same file name; names are compared without regard to case. A theme with a `[theme] base` of its own is built over that built-in theme whatever the colour scheme is (so it can be dark only or light only); without one it follows the colour scheme. A name with no file is the built-in theme;
3. `[appearance] accent_color` (when it is a colour): `colors.accent`, and `colors.accent_hover` as the same colour 15 percent lighter;
4. the snippets named in `[appearance] snippets_enabled`, in that order, from `<vault>/.exhaust/snippets/<name>.style` (then the global `snippets` folder); a name with no file is skipped.

A snippet's `@tokens` block sets tokens by name (`colors.*`, `sizes.*`, `fonts.*`, as in the table above; a bad value is ignored), and `callout.<type> { color: #rrggbb; }` sets `colors.callout_<type>`. Every other rule of a snippet (the widgets, states and properties of the list below) is read and left alone in 0.1.0; it is kept in the file and will take effect in a later version. Unknown keys of a theme file are kept in the theme and written back unchanged when the settings editor changes another token (comments, other sections and the order of the file stay too).

*Live reload.* A worker thread looks at the theme file and the enabled snippet files about four times a second, and lists the folders every two seconds. When one changed, was added or was deleted, the theme is built again and replaces the one on screen within a second; a deleted theme file falls back to the built-in theme. The interface thread never reads the files.

*The settings editor.* The page *Theme* of the settings (7d) shows the theme in use, a list to choose another, the snippets with a switch each, and every token as a row with its colour (or value) in a text field. Changing a token writes it into the user's theme file: into the file of the chosen theme, or, with the built-in one, into a new `custom.theme` in the vault's themes folder (named Custom, with the base of the colour scheme) that then becomes the chosen theme. The built-in themes are never changed. *Since 2026-12-10 (ISSUES 49):* the theme file is written by the themes worker (within a quarter second, in the order of the edits, and at the end at the latest), not on the interface thread; the page checks the value at once and refuses one the token does not take.

*The contrast check.* The editor warns when a pair of colours is hard to read (WCAG contrast ratio): `colors.text` on `colors.background`, on `colors.surface`, `colors.text_muted`, `colors.link` and `colors.error` on `colors.background` and `colors.code_text` on `colors.code_background` need 4.5 to 1; `colors.text_faint` and `colors.accent` on `colors.background` need 3 to 1. The built-in themes pass. A warning never stops a theme from being used.

## snippets/*.style

A plain text file in `.exhaust/snippets`, switched on and off in Settings. It does not use CSS. A file is a list of rules:

```
# comment
@tokens {
  colors.accent: #ff8800;
}

callout.my-type {
  color: #3a7;
  icon: lightbulb;
}

tab.active {
  background: #222;
  radius: 4;
}
```

- `@tokens { name: value; }` overrides theme tokens (the names above).
- `widget[.state] { property: value; }` styles a widget. Widgets: `editor`, `file-tree`, `tab`, `ribbon`, `sidebar`, `status-bar`, `graph`, `canvas`, `callout.<type>`, `code-block`, `settings`, `hotkeys`, `menu`, `popover`. States: `active`, `hover`, `focus`, `disabled`.
- Properties: `color`, `background`, `border`, `radius`, `padding`, `font`, `size`, `icon` (callouts only).
- Unknown widgets, states and properties are ignored and kept. Since: 0.1.0.

## Plugin manifest

`.exhaust/plugins/<id>/manifest.ini`:

| Name | Type | Default | Since |
| --- | --- | --- | --- |
| `id` | string | required (lowercase letters, digits, hyphens) | 0.1.0 |
| `name` | string | required | 0.1.0 |
| `version` | string | required (`x.y.z`) | 0.1.0 |
| `api` | int | required (Exhaust Lua API version, `1`) | 0.1.0 |
| `author` | string | empty | 0.1.0 |
| `description` | string | empty | 0.1.0 |
| `entry` | path | `main.lua` | 0.1.0 |
| `permissions` | list | empty | 0.1.0 |

### Permission names

`vault.read`, `vault.write`, `editor.read`, `editor.write`, `commands.register`, `ui.pane`, `ui.notice`, `settings.own`, `network`. A plugin can use only what its manifest lists, and the user approves the list when the plugin is turned on. `network` is always off until the user also turns on network use.

## Lua API (API version 1)

Everything is in the `exhaust` table. A function that needs a permission fails with an error if the plugin lacks it.

| Function | Permission |
| --- | --- |
| `exhaust.version()` | none |
| `exhaust.commands.register(id, name, fn, opts)` | `commands.register` |
| `exhaust.commands.run(id)` | `commands.register` for the plugin's own commands; `vault.write` or `editor.write` for a command of the application (it may rename, delete or rewrite notes) |
| `exhaust.vault.read(path)` | `vault.read` |
| `exhaust.vault.list(dir)` | `vault.read` |
| `exhaust.vault.exists(path)` | `vault.read` |
| `exhaust.vault.write(path, text)` | `vault.write` |
| `exhaust.vault.rename(from, to)` | `vault.write` (since 2026-12-07 it rewrites the links to the file, or to the files of a folder, as a rename in the file explorer does; while another rename is still being finished the file is moved and the status line says its links were not updated: ISSUES 77) |
| `exhaust.editor.text()` | `editor.read` |
| `exhaust.editor.selection()` | `editor.read` |
| `exhaust.editor.cursor()` | `editor.read` |
| `exhaust.editor.path()` | `editor.read` (since 2026-12-07: the file of the active tab from the vault, whatever view shows it, a note, a canvas, a base or a picture; `nil` when the tab has no file; ISSUES 79) |
| `exhaust.editor.replace_selection(text)` | `editor.write` |
| `exhaust.editor.set_text(text)` | `editor.write` |
| `exhaust.ui.notice(text)` | `ui.notice` |
| `exhaust.ui.add_pane(id, opts)` | `ui.pane` |
| `exhaust.settings.get(key)` | `settings.own` |
| `exhaust.settings.set(key, value)` | `settings.own` |
| `exhaust.events.on(name, fn)` | none |
| `exhaust.http.get(url)` | `network` |

Event names for `exhaust.events.on`: `vault-open`, `file-open`, `file-save`, `file-rename`, `editor-change`. Since: 0.1.0.

### The runtime (8b)

*Since 0.1.0.* `include/exhaust_plugins.h`, `src/plugins/`, Lua 5.4.7 vendored in `third_party/lua` (MIT; the core and the base, table, string, math, utf8 and coroutine libraries only).

**Where plugins are, what is approved.** A plugin is a folder `.exhaust/plugins/<id>/` with `manifest.ini` (the keys above, in a `[plugin]` section) and its entry file. Nothing runs until `[plugins] allow` is on (*Plugins* page of the settings, off by default) **and** the user has turned that plugin on and approved its permissions. The approvals are kept in `.exhaust/plugins.ini`, not in the plugin's own folder (a copy of a plugin from a sync tool or another vault must not bring its approval along):

| Section and key | Type | Default | Since |
| --- | --- | --- | --- |
| `[plugin.<id>]` `enabled` | bool | `false` | 0.1.0 |
| `[plugin.<id>]` `approved` | list of permission names | empty | 0.1.0 |
| `[plugin.<id>]` `version` | string | empty | 0.1.0 |

A plugin runs only when `enabled` is true, `[plugins] allow` is true and its manifest's permissions are all in `approved`; when a plugin's folder changes its permissions or its version, the approval no longer matches, the plugin stays off and the page says why. Turning a plugin on shows its name, author, description and permission list and asks. `network` is a permission name that can be approved, and the functions behind it make no request in 0.1.0 (`exhaust.http.get` fails with *network use is off*); no plugin can reach the network.

**The sandbox.** One Lua state for each plugin, all of them run on **one thread of their own** (never the interface's thread). Only the base library (without `dofile`, `loadfile`, `load`, `loadstring`, `require`, `collectgarbage` and `print`, which writes to the plugin log), `table`, `string`, `math`, `utf8` and `coroutine` exist: no `os`, `io`, `package` or `debug`, no way to read a file but through the API, no bytecode (a chunk that starts with the Lua binary signature is refused). Limits: the entry file may run for 1,000 ms when it is loaded, each callback (a command, an event, a pane's `render`) for 1,000 ms; the time spent waiting for the application is not counted; 32 MB of memory for the state. A plugin that goes over a limit gets an error (`time limit exceeded`, `not enough memory`) and is **stopped**: its commands and panes are removed and the page shows the error until the user turns it on again. A Lua error in a callback is logged (`.exhaust/plugins/<id>/log.txt`, the last 64 KB) and shown as a notice, and does not stop the plugin.

**Calls into the application.** `exhaust.editor.*`, `exhaust.ui.*` and `exhaust.commands.*` are carried out by the interface thread between two frames (the plugin thread waits for the answer, at most 10 seconds, then the call fails with `the application did not answer`); `exhaust.vault.*` and `exhaust.settings.*` are done on the plugin thread. A function without its permission raises `permission denied: <name>` (a Lua error, catchable with `pcall`).

**Paths** given to `exhaust.vault.*` are relative to the vault with `/` separators; an absolute path, a `..` part, a backslash, a drive letter or anything in `.exhaust` or `.trash` is refused (`path not allowed`). `vault.read` reads at most 8 MB and returns the text of the file as it is on disk (line endings and byte-order mark included); `vault.list(dir)` returns a table of names (folders end with `/`), sorted; `vault.write(path, text)` writes atomically (the old file stays if anything fails) and creates the folders; `vault.rename(from, to)` never replaces a file and does **not** update links (Exhaust's own rename does; see ISSUES 77). `vault.write` and `vault.rename` act on what the user approved when they turned the plugin on.

**The editor.** `exhaust.editor.text()` returns the whole text of the note in the focused editor (or `nil` when none is focused: a graph or a canvas has no editor). *Since 2026-12-09 (ISSUES 79):* a note shown in reading mode in the active tab counts as its editor for `text()` and `set_text(text)`; it has no selection or caret, so `selection()` and `cursor()` return `nil` and `replace_selection(text)` returns `nil` and `no note is open`; the page is drawn again from the new text. `exhaust.editor.selection()` returns three values: the selected text, and the byte offsets (from 0) of its start and its end (a caret gives an empty text); `exhaust.editor.cursor()` the byte offset of the caret (the moving end of the selection; the primary one when there are several). `replace_selection(text)` replaces every selection, `set_text(text)` the whole text; each is one undo step and returns `true`, or `nil` and `no note is open`. The edit is typing: the note is saved like any other typed change.

**Commands.** `exhaust.commands.register(id, name, fn, opts)`: `id` is lowercase letters, digits and hyphens; the command becomes `plugin.<plugin id>.<id>` in the command palette and the slash menu with the name `<plugin name>: <name>` (*since 2026-12-11, ISSUES 78:* the Hotkeys page lists it after Exhaust's own commands while the plugin runs, it takes shortcuts there like any command, they are kept in `hotkeys.ini` under the full id and work while the command exists; it has no default shortcut); `opts` may have `editor = true` (listed with the editor commands). `exhaust.commands.run(id)` runs one of the plugin's own commands or any command of Exhaust by its full id.

**Panes.** `exhaust.ui.add_pane(id, opts)` with `opts.title` and either `opts.text` (Markdown) or `opts.render` (a function that returns Markdown): the command `plugin.<plugin id>.pane-<id>` (*<plugin name>: Open <title>*) opens the text in a tab (the reading view, read-only); it is rendered again each time the command runs.

**Settings of a plugin.** `exhaust.settings.get(key)` and `exhaust.settings.set(key, value)` keep strings in `.exhaust/plugins/<id>/data.ini` (section `[data]`; key and value up to 1,000 bytes, at most 200 keys). A value comes back exactly as it was set, with any bytes, line breaks and NUL included: the file is INI, which trims spaces and cuts a value at ` #`, so the writer percent-encodes `%` as `%25`, `#` as `%23`, every byte under 0x20 and 0x7F as `%XX`, and a space that is first or last as `%20`; the reader decodes a valid `%XX` and leaves any other `%` as it is. (Since 0.1.0; a `data.ini` written before this has no `%` escapes, so a value that contains something like `%41` comes back as `A`.) A key has no `=`, `[`, `]` or line break.

**Events.** `exhaust.events.on(name, fn)`: `vault-open` (no argument), `file-open(path)`, `file-save(path)`, `file-rename(from, to)` and `editor-change(path)`; the last one is sent at most every 500 ms and only after the text has changed. Events are handled on the plugin thread, one after another, and are dropped when more than 64 wait.

**Not in 0.1.0.** Plugin views and file types (the README's wider promise), the community directory, a way to install a plugin from inside Exhaust, panes that refresh by themselves, plugin settings pages, and any network call.


## Canvas (6a)

A canvas is a `.canvas` file in the JSON Canvas 1.0 format (https://jsoncanvas.org): a JSON object with `nodes` and `edges`. Exhaust reads and writes all of it and keeps what it does not know.

**Reading.** Cards (`nodes`) are `text` (Markdown in `text`), `file` (`file` is a path from the vault, `subpath` a `#heading` or `#^block`), `link` (`url`) and `group` (`label`, `background`, `backgroundStyle`); each has `id`, `x`, `y`, `width`, `height` and an optional `color`. A card of another `type`, or an element of `nodes` that is not an object, is kept as it is and not drawn. Edges have `id`, `fromNode`, `fromSide`, `fromEnd`, `toNode`, `toSide`, `toEnd`, `color` and `label`; sides are `top`, `right`, `bottom`, `left` (without one the sides that face each other are used), ends are `none` and `arrow` (the start has none and the end an arrow when the file does not say). A card without an `id`, or with one another card has, gets a new one (the file is only written when the user changes something). A file that is not a JSON object is shown as a message and never written. An empty file is an empty canvas.

**Keeping.** Keys Exhaust does not know are kept, with their values as written (numbers keep their spelling: `1e2`, `2.50`), on the canvas, on every card and on every edge, and so is the order of the keys of every object. A canvas is written only after the user changed it.

**Writing.** The layout of the JSON Canvas samples and of Obsidian: a tab for each level, `"nodes":[` and `"edges":[` with one card or edge on each line, no space after `:` or `,`, an empty list as `[]`, a line break at the end only if the file had one. A file in this layout is written back byte for byte. A file in another layout is rewritten in this one after the first change (same content). New ids are 16 lowercase hexadecimal digits.

**Colors.** `"1"` to `"6"` are theme colors, no new tokens: 1 red `colors.error`, 2 orange `colors.warning`, 3 yellow `colors.callout_question`, 4 green `colors.success`, 5 cyan `colors.callout_tip`, 6 purple `colors.callout_example`. `"#rrggbb"` (or `#rgb`) is the file's own color and is used as it is. The grid is `colors.canvas_grid`.

**Settings** are the `[canvas]` keys above: `wheel` (the mouse wheel pans or zooms; Ctrl turns one into the other), `ctrl_drag` (`menu`: Ctrl-drag draws a box and then asks what to make there; `select`: it selects the cards in the box; Shift-drag always selects), `show_card_names` (the file name above a file card: `always`, `selected` or `never`), `snap_to_grid` (a grid of 20 canvas units for moving and resizing), `snap_to_objects` (moving lines the box up with the edges and middles of other cards within 6 pixels), `zoom_hide_threshold` (in percent: below this zoom cards are outlines; the default 100 hides the text of every card when the canvas is zoomed out from its natural size) and `new_file_location` (`vault`: the vault folder; `same_folder`: the folder of the open note; the other two values, which need a folder name no setting holds yet, behave as `vault` for now).

**Working in a canvas.** Mouse: a press on empty space and a drag pans; a click selects a card or an edge (Shift adds); a drag moves the selected cards (the cards inside a group move with it); a drag of the border of the selected card resizes it (at least 40 units); a drag from a dot beside the selected card to another card makes an edge (to empty space: to a new text card); a double click on empty space makes a text card and edits it, on a text card edits it (the editor covers the card and draws its text at the canvas zoom, as the card does, from 0.6 to 4 times the interface's size and at least 156 by 72 pixels: since 2026-12-11, ISSUES 56; it was the interface's size and at least 260 by 120), on a file card opens the file (at its `subpath` heading or block, since 2026-12-10, ISSUES 56), on a link card opens the address in the default browser, on an edge asks for its label, on a group asks for its name; the right button opens a menu. Keyboard (the canvas has the focus): arrows pan, or move the selected cards by 20 units (Shift: 100); `+` `-` zoom, `0` fits everything, `1` zooms to the natural size, Home fits the selection; Enter edits or opens the selected card (Shift: in a new tab) or asks for the selected edge's label; Delete and Backspace remove the selection; Ctrl+A selects everything; Ctrl+C, Ctrl+X and Ctrl+V copy, cut and paste cards (as JSON Canvas text on the clipboard, so they can go to another canvas; text that is not a canvas becomes a text card); Ctrl+Z, Ctrl+Y and Ctrl+Shift+Z undo and redo (the document's undo); Escape clears the selection, or ends editing a card.

**Editing and saving.** Every change goes into the note's document as one edit when the gesture ends (so one Undo takes it back), which puts it in the recovery journal and the autosave like typing. While a card's text is edited it is a Markdown editor over the card; it ends with Escape or a click elsewhere. What a file card shows is the start of the note (about 1500 bytes, read on the service thread; the part after `subpath` when there is one); a file that is not a note shows its name until the viewers of 6c exist.

**Link-safe rename.** Renaming or moving a file rewrites the `file` of every card that points at it and the links in the Markdown of text cards (like the links of a note); the canvas that moves keeps its cards' paths (they are from the vault). A canvas that cannot be read is left as it is and counted as one that could not be handled.

## Bases expressions (6b-i)

The language of filters, formulas and custom summaries of `.base` files and `base` code blocks. It follows the Bases help of Obsidian (the page on functions, the syntax and the formulas) and JavaScript where those say "follows JavaScript". It is `include/exhaust_base_expr.h`; nothing in it reads a file.

**Syntax.** Numbers (`1`, `2.5`, `.5`, `1e3`), text in single or double quotes (escapes `\n \t \r \b \f \0 \\ \' \" \uXXXX`), `true`, `false`, `null`, lists `[1, "a"]`, regular expressions `/pattern/flags` (flags `g i m s`; a `/` after an operand is a division), names, `.name`, `[index or name]` and calls `f(args)` and `value.f(args)`. Operators by precedence, tightest first: `!` and unary `-`; `* / %`; `+ -`; `< > <= >=`; `== !=` (also written `===` and `!==`); `&&`; `||`. Parentheses group. A name is letters, digits, `_`, `$` and non-ASCII characters, and may contain a `-` that is followed by a letter and has no space around it: `image-property` is one name, `price - age` and `price-5` are subtractions. Nesting is limited to 120 levels.

**Names.** `value`, `index` and `acc` inside `filter`, `map` and `reduce`; `values` in a custom summary; `file` (the row's file), `this` (the file the base is shown for), `note` and `formula` (followed by `.name` or `["name"]`); any other name is a property of the row's note (`price` is `note.price`), or null. A file value answers its fields (`file.name`, `basename`, `path`, `folder`, `ext`, `size`, `properties`, `tags`, `links`, `embeds`, `backlinks`, `ctime`, `mtime`), `.file` (itself) and, for any other name, the property of that note (`this.status`, `link("x").asFile().status`).

**Types.** null, boolean, number, string, date, duration, list, object, link, URL, file, regular expression, and the render values html, image and icon. An error is a value (shown in a cell); nothing throws. A missing value (null) makes the result of arithmetic and of a function called on it missing too, and is nothing in a text (`"a" + null + "b"` is `"ab"`); `==` between different types is false; `<` and the other orderings need two numbers, two texts, two dates or two durations (a missing value compares false with everything).

**Truth.** False: `false`, `0`, `NaN`, `""`, `null`, an empty list, an empty object. Everything else is true. `&&` and `||` return the operand that decided, as in JavaScript.

**Dates.** A date is a moment (`date("2025-01-01")` has no time of day, `date("2025-01-01 12:00:00")` has one); text is read as `YYYY-MM-DD`, with `HH:mm`, `:ss` and `.SSS` after it, `T` for the space and `Z` or `+hh:mm` at the end. Dates are in the system time zone. `date + "1M"`, `date - "2h"` and `date + duration("1d")` add or take away a duration; whole days keep a date without a time a date without a time; months are calendar months (January 31 plus a month is the last day of February); `date - date` is a duration of exact time; `date.year .month .day .hour .minute .second .millisecond`. A duration is written `1y`, `2M`, `1w`, `3d`, `4h`, `5m`, `6s`, `7ms` (also `year(s)`, `month(s)`, `week(s)`, `day(s)`, `hour(s)`, `minute(s)`, `second(s)`, `millisecond(s)`, with a space allowed after the number, decimals allowed and several amounts in a row: `1y 2M`); `duration * number`, `duration / number`, `duration + duration` and `duration - duration` work with the duration on the left; a duration has `.days .hours .minutes .seconds .milliseconds .weeks .months .years` (whole numbers, a month counting as 30.436875 days). Dates are shown as `YYYY-MM-DD` or `YYYY-MM-DD HH:mm:ss`.

**Numbers as text** are written as JavaScript writes them (`1e+21`, `1e-7`, `0.30000000000000004`). `round` rounds halves up; `toFixed` writes the exact decimal value of the number, rounded at the digit asked for with a tie going away from zero, as JavaScript does (`(2.5).toFixed(0)` is `"3"`, `(-2.5).toFixed(0)` is `"-3"`; `(1.005).toFixed(2)` is `"1.00"` because the double is a little under 1.005); the digits asked for are whole (NaN is 0).

**The 72 functions** (the 68 of the help, and the four list statistics `sum`, `mean`, `median`, `stddev` that the help's own summary example uses; `stddev` is the population standard deviation): global `escapeHTML date duration file html if image icon link list max min now number today random`; on any value `isTruthy isType toString`; date `date format time relative isEmpty`; string `contains containsAll containsAny endsWith isEmpty lower replace repeat reverse slice split startsWith title trim`; number `abs ceil floor isEmpty round toFixed`; list `contains containsAll containsAny filter flat isEmpty join map reduce reverse slice sort unique sum mean median stddev`; link `asFile linksTo`; file `asLink hasLink hasProperty hasTag inFolder`; object `isEmpty keys values`; regular expression `matches`. Choices where the help does not say: `title()` capitalises the first letter of each word and lowers the rest; `flat()` goes one level deep; `reverse()` returns a reversed copy; a text pattern in `replace` is not a regular expression and every occurrence goes; `link("[[Note#Head|Shown]]")` is a link to `Note`, heading `Head`, shown as `Shown`; `file(text)` is null when no file answers; `hasTag` ignores case and a leading `#` and matches nested tags (`x` matches `#x/y`); `sort()` puts null, then booleans, numbers, texts, dates and durations; `now()` and `today()` take the clock the program gives; a function called on null gives null (except `isTruthy`, `isType`, `toString` and `isEmpty`); URLs have the string functions. `max` and `min` take numbers or one list and skip nulls.

**Limits.** Evaluating one expression stops with an error after three million steps; formulas that use each other nest at most 12 deep and a circle is an error naming it (`circular reference: a -> b -> a`); a text made by `repeat` or `+` is at most one megabyte; regular expressions run with a match limit.

**Dates in text (Moment tokens).** `format` and the daily notes use `YYYY YY Y`, `M MM MMM MMMM Mo`, `D DD Do DDD DDDD`, `d dd ddd dddd do e E`, `w ww wo` (weeks start on Sunday and week 1 holds January 1) and `W WW Wo` (ISO weeks), `gggg gg GGGG GG`, `Q Qo`, `H HH h hh k kk`, `m mm`, `s ss`, `S` to `SSSSSSSSS`, `a A`, `Z ZZ`, `X x`, the long forms `L LL LLL LLLL l ll lll llll LT LTS` (English, US), text in `[square brackets]` and `\` before a character. Names are English. Reading a text back into a date (`ex_date_parse_format`, for daily notes) understands `YYYY YY M MM MMM MMMM D DD Do DDD DDDD ddd dddd H HH h hh m mm s ss S.. a A` and `[text]`.

## Bases files and views (6b-ii, 6b-iii)

*Since 0.1.0.* A base is YAML (`include/exhaust_yaml.h` over the vendored libyaml; `include/exhaust_base.h`), in a `.base` file or in a fenced block with the language `base`. **The file belongs to Exhaust**, but it is only written when the user changes the base (the view menu, the settings of a view, the source editor); opening, drawing and running never write it. The writer keeps every key it does not know (at any depth), the order of the keys, the style of each value (plain, quoted, flow or block) and anchors; **comments are not kept** (libyaml drops them). A file that is not valid YAML is shown as a message and never written.

**Keys.** At the top: `filters` (a filter for every view), `formulas` (name: expression), `properties` (a property's `displayName`), `summaries` (name: expression over `values`) and `views`. A filter is a string (an expression of *Bases expressions*) or a mapping with `and`, `or` or `not` holding a list of filters. A view has `type` (`table`, `list`, `cards`, `kanban`, `map`; another value is shown as a table), `name`, `filters`, `groupBy` (`property`, `direction`: `ASC` or `DESC`), `groupOrder` (the order of the groups; a group not listed follows, `null` is the group of rows with no value), `order` (the columns: a list of property ids, `file.name`, `note.price`, `formula.ppu`, or a bare name for a property of the note), `sort` (a list of `property` and `direction`), `limit`, and `summaries` (property id: a built-in summary name or a custom one from the top). Layout keys: table `rowHeight` (`short`, `medium`, `tall`, `extra tall`); list `markers` (`bullet`, `number`, `none`), `separator` (the text between the columns of an item, `, ` by default) and `indentProperties` (`true`: one column to a line); cards `cardSize` (the width in pixels at 100% zoom, 160 to 400), `image` (the property that holds a `#rrggbb` color or a text) and `imageAspectRatio` (height over width, 0.2 to 3), `imageFit`; kanban `columnWidth`; map `coordinates` (the property with `[latitude, longitude]`, `note.coordinates` by default). A key a layout does not use is kept and ignored.

**Data.** The files a view runs over come from the index on the service thread (`src/index/base_data.c`): every file of the vault with its frontmatter properties (typed by the index), tags, links and embeds, and its creation and modification time. Results are made there too (`ex_base_run`) and handed to the interface as one finished result; the interface thread never runs a view.

**In a note.** A fenced block `` ```base `` and a line that is only `![[File.base]]` or `![[File.base#View]]` are shown in reading mode as the Markdown of the view (a table, or a list for a list view), with `this` the note. The note's text is never changed.

**The view (6b-iii).** A `.base` file opens in a tab of its own (view `base`). The toolbar has the view menu (the views of the base, add a view of a type, rename, delete), *Results* (copy to the clipboard as a Markdown table, export as CSV, limit, run again), *Settings* (the layout keys above, as a menu) and *Edit source* (the YAML in an editor; typing there is the same as editing the file). Every change from a menu is **one edit of the document** (so the recovery journal, the autosave and Undo cover it; Undo gives back the very same text). The view runs again about a second after the vault changed and at once after the base changed. A group heading collapses and opens its group (not saved). A file name, a link or an address in a cell opens on a click; right click: open, open in a new tab, copy, export. The table draws only the rows in view and keeps its header and the summary row; the list, cards and kanban layouts skip by arithmetic the rows above and below the view, so a frame costs the same for 20,000 rows as for 20 (test `frame_budget`). *Map:* the pins are drawn on a plain grid of longitude and latitude; map tiles need the network and are not built in 0.1.0 (the README's optional tile address has no setting yet: ISSUES 59).

**Export.** *Export as CSV* writes `<base name> - <view name>.csv` beside the base (a number is added when the name is taken); a save dialog comes with the PDF export (6e). The CSV has the headings, then one line per row, quoted as RFC 4180.

**Commands.** `bases.create-new-base` (a new `Untitled.base` with one table view, beside the open note), `bases.add-view`, `bases.switch-view` (opens the view menu), `bases.copy-table-to-clipboard`, `bases.add-item` (a new note beside the base; the view's filters are not applied to it), `bases.insert-new-base` (a `base` block with one table view, in the editor). The switch is `[features] bases`.

## Pictures (6c-i)

*Since 0.1.0.* `include/exhaust_image.h` decodes PNG, JPEG, GIF and BMP (stb_image), WebP (libwebp, decoder only), AVIF (an own reader of the ISO base media file format and dav1d) and SVG (nanosvg) into 8-bit RGBA with straight alpha. The format is found from the first bytes (the extension is only used by the file explorer). **Limits:** a side over 16384 pixels or more than 100 million pixels is refused before anything is allocated; a file over 64 MB is not read; a picture bigger than 4096 on its long side is reduced (a box filter weighted by alpha) and keeps the size the file says (`src_w`, `src_h`); an SVG is drawn at the width asked for (its own width when none, at most 4096). **JPEG** is turned by its EXIF orientation (values 1 to 8). **GIF** gives its first frame; **WebP** has no animation; **AVIF**: the primary item (`av01`, or a `grid` of `av01` tiles), an alpha item that refers to it with `auxl`, the properties `ispe`, `irot` and `imir`; the colour comes from the AV1 sequence header (matrix, range, 8, 10 or 12 bits, 4:0:0, 4:2:0, 4:2:2, 4:4:4; chroma is repeated, not interpolated); ICC profiles, HDR tone mapping, `iovl`, `clap` and image sequences are not built. **SVG:** nanosvg has no CSS, text or filters.

**The picture cache** (`include/exhaust_imagecache.h`, one for the window): textures found by path (and for an SVG by the width it is drawn at: 256, 512 ... 4096); the first `get` for a path asks the application's loader (a service-thread job, `QJ_IMAGE`, which reads and decodes); the pixels go to the video card about a million pixels a frame; the textures are kept under 128 MB, the one drawn longest ago dropped first; a change of the vault's files drops every entry (the pictures open are read again). A texture belongs to one window: pop-out windows show a message instead. **The image tab** (`include/exhaust_imageview.h`): tab view `image`; mouse wheel zooms about the pointer (0.02 to 32 times), a press and drag pans, a double click toggles fitted and the picture's own size; keys `+`, `-`, `0` (fit), `1` (own size), arrows, Home. Nothing here writes a file.

## Audio (6c-ii)

*Since 0.1.0.* `include/exhaust_audio.h`. **Decoders** (found from the first bytes: `RIFF...WAVE`, `fLaC`, `OggS`, an `ID3` tag or an MP3 frame header): WAV and FLAC by lib-Peep, MP3 by dr_mp3, Ogg Vorbis by stb_vorbis. lib-Peep reads from memory and allocates nothing; for a FLAC file the decoder lends it a workspace (64 KB, more when lib-Peep says so, at most 64 MB). Every decoder gives interleaved stereo 16-bit at the file's own rate: mono is duplicated, three or more channels use the first two, a source wider than 16 bits is truncated (lib-Peep's default: bit-exact for 16-bit sources). A file is read whole into memory, at most 256 MB, by a service-thread job (`QJ_AUDIO`) that also opens the decoder (an MP3's frames are counted: this is why it is not done on the UI thread) and the player's output device. **The player** (`ExPlayer`): one SDL3 audio stream for the window; its callback (the audio thread) reads the state and a seek request from atomics, decodes at most 1024 frames at a time into a buffer on its own stack, writes the position to atomics and gives silence when paused or at the end; it takes no lock of ours, allocates nothing and reads no file. Attaching a decoder locks the stream for an instant (SDL does not run the callback meanwhile), switches the stream's input format to the new file's rate (SDL converts rate and channels to the device) and starts paused at the beginning. Volume is SDL's stream gain (0 to 1). **The tab** (`include/exhaust_audioview.h`, tab view `audio`): opening it asks for the file (paused); the player holds one file at a time, so a tab whose file is not the one held shows "loading" and Play loads it and plays when it arrives; Space, Left and Right (5 seconds), Up and Down (5% of the volume), Home. A file that cannot be played says why; for `.m4a`, `.webm` and `.3gp` (libmpv's, 6c-iii) it says the media add-on is not installed and offers *Open externally* (the system's own program). Nothing here writes a file.

## libmpv (6c-iii)

*Since 0.1.0.* `include/exhaust_mpv.h`. **Loading.** libmpv is opened with `SDL_LoadObject` the first time a media file is opened, from (in this order) the path in the environment variable `EXHAUST_MPV_LIB` (for tests and the add-on's installer), `addons/<name>` next to the program, then the system's names: `libmpv.so.2`, `libmpv.so.1`, `libmpv.so` (Linux), `libmpv.2.dylib`, `libmpv.dylib`, `/opt/homebrew/lib/libmpv.dylib`, `/usr/local/lib/libmpv.dylib` (macOS), `libmpv-2.dll`, `mpv-2.dll`, `mpv-1.dll`, `libmpv.dll` (Windows). 15 functions are resolved by name and the client API's major version must be 2; a library that fails either test is unloaded and the reason kept. Nothing is linked. **A player** (`ExMpv`) is one libmpv handle and one thread: the thread reads libmpv's events and properties (`time-pos`, `duration`, `pause`, `width`, `height`) into atomics and, for video, draws each new frame with the **software renderer** (`MPV_RENDER_API_TYPE_SW`, format `rgb0`) at the size the widget asked for into a buffer; two buffers are swapped under a short lock, and the interface takes the latest with `ex_mpv_frame` and uploads it as a texture. The interface thread never calls libmpv; opening (a service-thread job, `QJ_MPV`) and closing (`ex_mpv_close_async`: a detached thread) can take a moment. Options set: `config=no`, `load-scripts=no`, `ytdl=no`, `terminal=no`, `input-default-bindings=no`, `osc=no`, `load-unsafe-playlists=no`, `access-references=no`, `use-filedir-conf=no`, `pause=yes`, `keep-open=yes`, `idle=yes`, `vo=libmpv` (`vo=null` and `vid=no` for audio only), `audio-display=no`. Only a local file path is passed. **The tab** (`include/exhaust_mediaview.h`, tab view `media`): the picture fitted in the pane, a bar below with play and pause, the position, and the volume; mouse and keys as the audio tab; a double click on the picture toggles play. One libmpv player at a time; starting another closes the first and pauses the built-in player (one sound at a time). A player whose file fails shows libmpv's error and *Open externally*. **Tests** use a stand-in library (`tests/stub_mpv.c`, built as a shared library) that behaves as a very small player; no real libmpv is used in CI (the add-on package, 9d, is checked by the owner by hand).

## PDF (6c-iv)

*Since 0.1.0.* `include/exhaust_pdf.h`. **Loading:** `SDL_LoadObject` from `EXHAUST_PDFIUM_LIB` (tests), `addons/pdfium.dll`, `addons/libpdfium.dylib` or `addons/libpdfium.so` next to the program, then the system's name; 38 functions of the public API are resolved by name (a library that lacks one is refused). The library is started once with the configuration of version 2 and no isolate. **One thread a document:** PDFium may be used by one thread at a time, so each open document has a thread and every call happens there; the interface posts requests (`render` a page at a pixel size, `text` of a page with the box of every character, `links` of a page, `search` of the whole document) and polls results; a request of the same kind for the same page replaces one still waiting; a search replaces a running search and stops at its next page; results of a search arrive in pieces (the hits of some pages), the last has `done`. Pages are drawn white with PDFium's flags 0 (no annotations or form widgets), as BGRA, and handed on as opaque RGBA. **Privacy:** Exhaust never calls PDFium's form-fill environment, JavaScript, save, print or network functions; a link is reported as `page` (inside the document) or `uri` (an address), a launch action, a remote or embedded go-to and a link with no target are dropped; the address is only given to the application, which asks the user and then opens it in the system browser through the path of an external link in a note. **The tab** (tab view `pdf`, `include/exhaust_pdfview.h`): pages in a column, fit width (the default), fit page or a zoom of 0.05 to 8 times; only the pages near the window are rendered and kept (4 on each side of it); the outline (bookmarks, up to 16 deep) opens on the left; search is typed into the box (it searches as you type); selection is within one page, by character; Ctrl+C copies the selection as text. **Links to a selection:** the fragment of a link to a PDF is `#page=N&selection=S,E` (the page counted from 1; S the index of the first character and E the index after the last, among the characters PDFium reports for that page's text); `ex_pdf_parse_fragment` reads it; Ctrl+Shift+C copies `[[name.pdf#page=N&selection=S,E]]` (`[[name.pdf#page=N]]` with no selection). **Tests** use a stand-in library (`tests/stub_pdfium.c`: three pages, an outline, links of every kind, text and search); the real PDFium is the owner's check with the add-on package.

## The add-on package and the real libraries (R1)

*Since 0.1.0.* PDFium and libmpv are not in the core install. Where they are looked for is in the sections above (`addons/` next to the program, an environment variable for tests, then the system's name). **What R1 added is the proof against the real libraries**, because the stand-ins (`tests/stub_pdfium.c`, `tests/stub_mpv.c`) were written by the same hand as the code and could not say whether a real library behaves as the code assumed.
- **Tests.** `mpv_real` (`tests/test_mpv_real.c`) and `pdf_real` (`tests/test_pdf_real.c`, on `tests/data/real.pdf` which `tools/make_test_pdf.py` writes) run the player and the document service on a real libmpv and a real PDFium. They are registered only when a library is given (`-DEXHAUST_MPV_REAL_LIB=/path/to/libmpv.so.2`, `-DEXHAUST_PDFIUM_REAL_LIB=/path/to/libpdfium.so`), so the core build needs none. `mpv_real` writes its own files (a 64 by 48 `.y4m` video of ten red, ten green and five blue frames, and a one-second `.wav`): it checks the 15 functions resolve and the client API is 2.x, the picture size and duration, frames at the size asked for in the right colours and opaque, seeking, play to the end, an audio file, a file that is not media, a file that is not there, a playlist that names an address on the loopback (**nothing connects**), and opening and closing again and again. `pdf_real` checks the 38 functions, the pages and their sizes (a rotated page too), the title and the outline, rendering (the text is drawn), the characters with their boxes (accents come out as Unicode), search and the case switch, the links (an address, a jump, nothing for a launch or a form submission), damaged files, and **privacy**: a document with an address on the loopback in a link, a form submission, the page's own action and a script is opened, rendered, read and searched three times and nothing connects. The old tests `pdf_viewer` and `pdf_private` still run against the stand-in (the interface); they assert the stand-in's own values, so they are not run against a real library.
- **Found with the real libmpv (2026-12-05, libmpv 0.37, client API 2.2):** (1) with `keep-open` a real libmpv sends **no end-of-file event**: it pauses on the last frame and sets the property `eof-reached`, so the end was never noticed and playing again did not start over (the stand-in sent the event); the player now reads `eof-reached` while paused (state `ended`). (2) On a machine **with no sound device** an audio file failed (the state went to `failed`): the option `audio-fallback-to-null=yes` is now set, so it plays silently and the position moves. (3) **Play after the end sometimes did nothing** (about one run in four under a loaded or slow build): playing again from the end unpaused first, and libmpv, which keeps the last frame, paused on it again at once, so the seek to the start then left the player paused at 0; the seek now comes before the unpause. The rest (colours, sizes, alpha, seeking, the failure messages, the privacy of playlists) was as written. **Leak checking:** a sanitizer build reports leaks that are inside libmpv's own dependencies (allocated while the library is loaded); run `mpv_real` with `ASAN_OPTIONS=detect_leaks=0`, and it is not registered in the sanitizers job.
- **CI.** The job `addon-real` (Linux and macOS) fetches PDFium with `tools/fetch_addons.sh` and runs the two tests; libmpv comes from the system's package on Linux (`libmpv2`) and Homebrew on a Mac. PDFium is a build of upstream PDFium **without V8 and without XFA** (the "pdfium-*" files of `bblanchon/pdfium-binaries`, release `chromium/8152`, not the "pdfium-v8-*" files), pinned by its release tag and by SHA-256 in `tools/addons.sha256`: **a file that is not yet listed there is accepted with a CI warning that prints its hash**, to be copied into that file in the next commit (a cloud session cannot read the release to pin it first), and one that is listed must match. The job uploads the library and its licences as the artifact `addon-pdfium-<platform>`. **Not built yet:** a Windows job; libmpv as a file of the package (Linux and macOS use the system's; shipping an LGPL build is the owner's decision, `docs/NEXT.md` R1); the hand check of the package by the owner (`docs/HANDTEST-R1-R3.md`).

## Embeds (6c-v)

*Since 0.1.0.* **Notes** (`include/exhaust_embed.h`, `src/index/embed_expand.c`, run by the service thread after queries and bases): in the text reading mode shows, a line that is only `![[name]]`, `![[name#Heading]]` or `![[name#^block]]`, where the name has no extension or `.md` and resolves through the index like a link, is replaced by `> *name*`, `>` and the embedded text (at most 3000 bytes, as the page preview gives it) with every line quoted; a heading adds ` > Heading` to the title. Not inside a code fence; not for names with another extension; not for a name that does not resolve; the embedded text is not expanded again; at most 8 embeds a note. The note is never changed. **Media** (the reading view, `src/ui/reading_view.c`): a paragraph whose only content is an embed or a Markdown image whose address is a file of the vault. Written as `name|size#fragment`: `size` is `640x480` or `100` (a width in points); `#fragment` follows the name. Pictures (kind by extension: `.avif .bmp .gif .jpeg .jpg .png .svg .webp`) are drawn from the picture cache at the size written (the natural size, at most the column's width, when none; a picture that is not loaded yet is a 16:9 box until it is, and the layout is made again when it arrives); audio (`.flac .m4a .mp3 .ogg .wav .3gp`), video (`.mkv .mov .mp4 .ogv .webm`), PDFs and canvases are cards (a rounded box with the kind, the file name and for a PDF its fragment); a click gives the link handler `path#fragment` as an embed link: an audio file the built-in decoders take plays or pauses on the one player, anything else opens in a tab and a PDF goes to `page=N` (and selects `selection=S,E`). An address (`http://` or `https://`) is a placeholder card, nothing is fetched. A name that does not resolve is shown as `[embedded: name]`. **Links:** `[[f.pdf#page=3&selection=120,148]]`, and links to pictures, audio, video and canvases, open that file (a PDF at the page and the text) instead of making a note.

## Math (6d-i)

*Since 0.1.0.* **Where it shows:** the reading view draws `$$ ... $$` blocks centered in display style and `$...$` in the text style, with STIX Two Math (built in, SIL OFL 1.1, `third_party/fonts/stix-two-math/`, version 2.13b171, 838 KB); the editor (source mode, live preview) shows the source as before. **How:** `include/exhaust_math.h`, `src/text/math.c`: a parser for the LaTeX subset below, then TeX's layout rules (Appendix G) with the numbers of the font's OpenType `MATH` table read through HarfBuzz's `hb-ot-math` (the constants, size variants and glyph assemblies of stretchy signs, italic corrections, accent positions). The result is a list of glyphs (font glyph index, position, size) and rules, in units of the font size (em), so the layout does not depend on the pixel size, and a cache keyed by a hash of the source, the style and the font keeps layouts between frames. Nothing is laid out on a worker: one equation takes well under a millisecond, and the reading view makes the layouts while it lays out the page, at most 24 new ones in a pass (the others show as source until the next frame, which lays out again), so the cost of a frame does not grow with the number of equations; layouts are kept in a cache keyed by a hash of the source and the style and dropped when a pass does not ask for them. No setting; the text color is the note's text color. **Supported:** letters (italic, as TeX does), digits, `+ - = < > ( ) [ ] / | ! , ; : . ' *`; `^` and `_` (also both, and `'` for a prime); `{...}` groups; `\frac`, `\dfrac`, `\tfrac`, `\binom`; `\sqrt` and `\sqrt[n]`; `\left` ... `\right` with `( ) [ ] \{ \} | \| \langle \rangle \lfloor \rfloor \lceil \rceil .` (stretched to the content); big operators `\sum \prod \coprod \int \iint \iiint \oint \bigcup \bigcap \bigvee \bigwedge \bigoplus \bigotimes` (larger in display style, limits above and below for the sums, products and unions in display style, `\limits` and `\nolimits` change that), the functions `\sin \cos \tan \cot \sec \csc \arcsin \arccos \arctan \sinh \cosh \tanh \log \ln \lg \exp \det \dim \ker \gcd \deg \arg \hom \Pr` and `\lim \limsup \liminf \max \min \sup \inf`, `\operatorname{name}`; Greek letters (`\alpha` ... `\omega`, the capitals that differ from Latin ones, `\varepsilon \vartheta \varphi \varpi \varrho \varsigma`); about 130 symbols (relations, arrows, operators, `\infty \partial \nabla \forall \exists \emptyset \ldots \cdots \vdots \ddots` and more: the table is `symtab` in `src/text/math.c`); accents `\hat \check \tilde \bar \vec \dot \ddot \widehat \widetilde \overline \underline`; `\overset`, `\underset`, `\stackrel`; *since 2026-12-09 (ISSUES 66)* `\overbrace{x}` and `\underbrace{x}` (a brace stretched to x, its script a label above or below it, in text style too), `\xrightarrow{a}` and `\xleftarrow{a}` with an optional label under the arrow (`\xrightarrow[b]{a}`; the arrow grows with its labels), and `\not` (`\not=` and `\not` before `< > \in \ni \equiv \sim \simeq \approx \cong \subset \supset \subseteq \supseteq \leq \geq \mid \parallel \exists` are the font's negated sign; before anything else a slash is drawn through it); `\boxed{x}` (x in a frame of four rules) and `\substack{a \\ b}` (lines in script style centred one under the other, the whole on the math axis: the limits of a sum over two conditions); a stretched sign that is longer than the font's largest form is assembled from its parts side by side (before, a long horizontal assembly was stacked like a tall one); fonts `\mathrm \mathit \mathbf \boldsymbol \mathbb \mathcal \mathfrak \mathsf \mathtt \text \textbf \textit` ; spaces `\, \: \> \; \! \  \quad \qquad ~`; `\displaystyle \textstyle \scriptstyle \scriptscriptstyle`; the environments `matrix pmatrix bmatrix Bmatrix vmatrix Vmatrix cases aligned` (rows end with `\\`, cells with `&`). **Spacing** follows TeX's table of atom classes (ordinary, operator, binary, relation, opening, closing, punctuation, inner) and drops the thick and medium spaces in script styles. **Errors:** an unknown command, an unmatched brace or `\left`, an unknown environment or an input over 8192 bytes or 64 levels deep gives no layout: the reading view shows the source as it was written, in the error color. Math is never changed in the note. *Since 2026-12-10 (ISSUES 66):* the environments `align`, `align*`, `alignat` (its column count is read and the pairs counted by `&`), `split`, `gather`, `gather*`, `gathered`, `equation`, `equation*`, `multline`, `multline*` (all without numbers, the cells in display style; `multline` is centred), `dcases`, `rcases`, and `array` and `darray` with their column letters (`l`, `c`, `r`; `|` is read and not drawn); `\tag{x}` draws `(x)` 2 em after the equation (not at the page's edge) and `\tag*{x}` draws `x`; `\notag` and `\nonumber` draw nothing. *Since 2026-12-11 (ISSUES 66):* `\color{c}` colours what follows it to the end of its group and `\textcolor{c}{x}` colours x; `c` is `#rrggbb` or one of `black white red green blue cyan magenta yellow orange purple violet brown pink gray grey lime olive teal darkgray lightgray navy`; an unknown colour is an error (the source shows); the PDF export draws the colours too. Not built: equation numbers, `\newcommand`; math in live preview is drawn since 2026-12-10 (inline equations and `$$` blocks), not in source mode.

## Mermaid (6d-ii, 6d-iii)

*Since 0.1.0.* **Where it shows:** the reading view draws a fenced code block whose language is `mermaid` as a diagram, centered, shrunk to the width of the page (never enlarged) and in the theme's colors; the editor shows the source. A diagram that cannot be parsed or laid out is shown as its source in the error color with one muted line under it that says why (`Mermaid: ...`). Nothing is fetched or run: Exhaust has its own parsers and layouts for the types below, no JavaScript and no web view. **How:** `include/exhaust_diagram.h` and `src/diagram/` turn the text into a list of items (shapes with a box, polylines with heads at their ends, texts, pie slices) in units of the font size, with no renderer involved; `src/ui/diagramdraw.c` draws the items. `ex_diagram_dump` prints the whole layout, one item a line with numbers to two decimals: that listing is the *golden render output* of the tests (`tests/data/mermaid/*.golden`, compared token by token with a tolerance of 0.03 so rounding on another system cannot fail it; `test_mermaid DATA_DIR --update` writes them again after the pictures have been looked at). Text widths are the sum of the advances of the built-in interface font (no kerning), so a layout never depends on the system's fonts. A layout is cached by a hash of the source; the reading view makes at most 3 new layouts in a pass (the others show as source until the next frame, which lays out again). Limits: 40,000 bytes of source, 600 nodes (flowchart), 40 participants and 1,500 events (sequence), 300 classes, 400 states, 300 entities, 100 slices, 300 tasks; more gives an error. A diagram may start with front matter (`---` ... `---`) and `%%` comment lines, which are skipped; `%%{init}%%` directives, `accTitle` and `accDescr` are read and ignored. **Since 2026-12-07 (styles, titles, links):** the front matter's `title:` (and a sequence diagram's `title` line) is drawn in bold above any diagram (a pie and a gantt chart draw their own); colors given by the diagram are content and are drawn as written: `classDef name fill:...,stroke:...,color:...,stroke-width:...,stroke-dasharray:...,font-weight:bold` (`classDef default` applies to every node), `class A,B name`, `A:::name`, `style A ...` and, in flowcharts, `linkStyle 0,2 ...` and `linkStyle default ...`; a color is `#rgb`, `#rgba`, `#rrggbb`, `#rrggbbaa`, `rgb()`, `rgba()`, `hsl()`, `hsla()`, a CSS color name or `transparent`/`none` (`!important` is dropped); a fill without a `color` makes the text the theme's text or background color, whichever reads better on it, and so does text of the theme's color drawn on a shape the diagram colors (a sequence `rect`). A diagram can hold 160 colors; the PDF export blends a color's alpha with the page. Obsidian's `class A internal-link` makes a flowchart node a link to the note its text names, and `click A href "url"` (or `click A "url"`) a link to the address (an address without `://` or `mailto:` is a note); the text of such a node is in the link color and a click in reading mode or live preview follows it like any link (`ex_diagram_link`); `click A callback` and `click A call f()` would run a script and are ignored.

**Flowchart** (`flowchart` or `graph`, then `TD`, `TB`, `BT`, `LR` or `RL`; default top to bottom; statements are separated by lines or `;`): nodes `A`, `A[text]` (rectangle), `A(text)` (rounded), `A([text])` (stadium), `A[[text]]` (subroutine), `A[(text)]` (cylinder), `A((text))` (circle), `A(((text)))` (double circle), `A{text}` (diamond), `A{{text}}` (hexagon), `A>text]` (flag), `A[/text/]` and `A[\text\]` (parallelograms), `A[/text\]` and `A[\text/]` (trapezoids); text may be quoted (`"..."`, so it can hold brackets), `<br/>` and `\n` break lines, `#quot; #amp; #lt; #gt;` and numbered characters (`#9829;`) are decoded and other tags are dropped; a Markdown string (`` "`The **cat**`" ``) loses its `*` and `_` markers (it is drawn in one style; *since 2026-12-11, ISSUES 67*, a label that is wholly `**bold**` or `*italic*`, or wholly inside `<b>`, `<strong>`, `<i>` or `<em>` (nested, any case), is drawn bold or italic; a label with two separately styled parts stays plain, in every kind of diagram); a label, or an `@{ }` block, may go on over several lines (a line break in it is a break in the label, without the next line's indent); `:::class` gives classes (above). **Since 2026-12-07** `A@{ shape: name, label: "text" }` gives a node one of Mermaid's named shapes (`rect`, `rounded`, `stadium`, `subproc`, `cyl`, `circle`, `dbl-circ`, `diam`, `hex`, `lean-r`, `lean-l`, `trap-b`, `trap-t`, `odd` and all their other names); a shape Exhaust has no outline of (`doc`, `bolt`, `hourglass`, `tri`, ...) is drawn as the nearest one; `icon`, `img` (never fetched) and other keys are read and ignored. A link may have an id (`A e1@--> B`); `e1@{ ... }`, and `@{ }` on a subgraph's id, are read and ignored. A comment may follow a statement (` %% text`) in every diagram type. Links: `-->`, `---`, `-.->`, `-.-`, `==>`, `===`, `~~~` (takes part in the layout, not drawn), `--o`, `--x`, `<-->`, `o--o`, `x--x`, with text as `-->|text|` or `-- text -->` (`-. text .->`, `== text ==>`); chains (`A --> B --> C`), groups (`A & B --> C & D`), a link to the node itself (a loop on its right). `subgraph id [Title]` ... `end`, nested, with the box drawn around its nodes (nodes belong to the subgraph in which they are first written); `direction` inside a subgraph is kept while no link crosses the subgraph's edge, and the chart's direction is used otherwise (as Mermaid does). **Layout:** layered: cycles are broken by turning the links that close them, ranks follow the longest path, every long link has a point on every rank, the order in a rank is improved by barycenter sweeps and the position across by isotonic regression (nodes keep their order and a minimum gap), the rank between two node ranks holds the link labels. The same input always gives the same picture. **Subgraphs (since 2026-12-07):** every subgraph is laid out on its own and placed as one block in the layout around it, so a subgraph's box never covers a node outside it; a link that crosses a subgraph's edge gets an invisible anchor inside the block (before its node for a link coming in, after it for one going out) and leaves the block through it, or straight out of the node's side when the outer layout turned the link round to break a cycle. Links are curved through their points (Mermaid's `basis` curve, also in class, state and entity-relationship diagrams), ending on the outline of the node (an ellipse and a diamond by their own equation, the rest by their box).

**Sequence diagram** (`sequenceDiagram`): `participant A`, `participant A as Alice`, `actor A as Bob` (an actor has rounded ends), `create participant` (like `participant`); messages `->>` and `-->>` (arrow head; dashed for `--`), `->` and `-->` (no head), `-x` and `--x` (cross), `-)` and `--)` (open head), `A->>B: text`, `A->>+B` activates B, `B-->>-A` deactivates B; `activate A` and `deactivate A`; `Note over A`, `Note over A,B`, `Note left of A`, `Note right of A`; `autonumber` (a number before the text); blocks `loop`, `alt`/`else`, `opt`, `par`/`and`, `critical`/`option`, `break` and `rect` (a frame without a title; `rect rgb(...)` fills the band with the color, behind the messages), nested; `box [color] [title] ... end` groups the participants created inside it in a box behind them from top to bottom, with the title above (a first word that reads as a color colors the box; `transparent` leaves it unfilled); `title Text` is drawn above the diagram; `link`, `links` and `destroy` are skipped. **Since 2026-12-07:** `<<->>` and `<<-->>` have a head at both ends; the central-connection marks `()` (`Alice()->>()John`) are read and not drawn. Participants are drawn at the top and the bottom with dashed lifelines; the columns are spread so every message and note fits between its participants; a message to oneself is a loop; an activation is a thin box on the lifeline, nested ones are shifted. Errors: a message line without a known arrow, a note without `over`, `left of` or `right of`, `else`, `and` or `option` outside a block, `end` without a block, a block not closed.

**Class diagram** (`classDiagram`): `class Name`, `class Name { ... }` with one member a line (a member with `(` is a method and goes below the line, the others are attributes), `<<annotation>>` inside the body or as `<<interface>> Name`, `Name : member`, `class A["Shown name"]`, generics written `List~int~` shown as `List<int>`, `direction`; relations `<|--` `--|>` (inheritance, a triangle at the parent), `*--` `--*` (composition, filled diamond), `o--` `--o` (aggregation), `<--` `-->` (association, open arrow), `<..` `..>` (dependency, dashed), `<|..` `..|>` (realization, dashed triangle), `--` `..` (links), each with cardinalities in quotes on both sides (`A "1" --> "0..*" B`) and a label after a colon. The class on the left of a relation is above the one on the right. A class box has the annotation in guillemets, the name in bold, then the attributes and the methods, separated by lines. `namespace`, `note`, `click` and `link` are read and ignored; `classDef`, `style Name ...`, `cssClass "A,B" name` and `class A:::name` color a class's box, texts and dividers. **Since 2026-12-07:** a name may be any text in backticks (`` class `Animal Class!` ``); a relation may have a head at both ends (`<|--|>`, `*--o`) and the lollipop `()--` / `--()` (an open circle). **Since 2026-12-09 (ISSUES 68):** a member ending in `*` is abstract and drawn in italic, one ending in `$` is static and underlined (`someMethod()*`, `String field$`; a method's mark may also follow its `)`: `make()$ Shape`); the mark is not drawn.

**State diagram** (`stateDiagram` and `stateDiagram-v2`): states `A`, `state "Long name" as A`, `A : description` (more lines add up; a state with a description shows its name in bold above a line), `[*]` as the start (a dot) when it is written first in a transition and as the end (a circle with a dot) when it is last, one of each in every composite state; transitions `A --> B : label`; `state X { ... }` composite states, laid out on their own and shown as a box with the title and the inside (a transition between states of different composites is drawn to the box of the composite at the level where they meet); `state X <<choice>>` (a diamond), `<<fork>>` and `<<join>>` (a bar); `note right of A : text`, `note left of A : text` and `note right of A` ... `end note` (a note box tied to the state by a dashed line; since 2026-12-10, ISSUES 68, it stands beside its state on the side it names, where that place is free, and below it otherwise); `direction`; **since 2026-12-09 (ISSUES 68)** `--` inside a composite state starts a concurrent region: each region has its own `[*]` start and end and is laid out on its own, side by side (one under the other when the flow is `LR` or `RL`), with a dashed line between them (outside a composite it is ignored, as Mermaid does); `click`, `hide` and `scale` are read and ignored; `classDef`, `class A,B name`, `A:::name` (also in a transition) and `style A ...` color a state (a composite state's box too).

**Entity-relationship diagram** (`erDiagram`): entities written in relationships or with a body `NAME { type name PK, FK "comment" }` (keys `PK`, `FK`, `UK`; the columns are type, name, keys, comment), an alias `p[Person]`, relationships `A ||--o{ B : label` where each side is one of `||` (exactly one), `|o` / `o|` (zero or one), `}|` / `|{` (one or more) and `}o` / `o{` (zero or more), the line `--` (solid, identifying) or `..` (dashed, non-identifying), the label plain or in quotes; `direction`. The marks are drawn as crow's feet and bars at the ends of the line. An entity name may hold `-`. **Since 2026-12-07:** an entity name in quotes (`"This ❤ Unicode"`, Markdown markers dropped), a line with an entity alone, `:::class` after a name (with `classDef`, `class` and `style` it colors the entity), no spaces around the relation (`id1||--||id2`), the cardinalities in words (`only one`, `zero or one`, `one or more`, `zero or more`, `1`, `1+`, `0+`, `many(0)`, `many(1)`, with `to`, or `optionally to` for a dashed line), and `subgraph` ... `end` (its entities are drawn; the group's box is not yet).

**Pie chart** (`pie`, then `showData` and `title text` on that line or on lines of their own, then `"label" : value` lines): slices run clockwise from the top, the largest first (equal ones in the order written), in the callout colors in an order that keeps neighbours apart (blue, green, yellow, orange, red, purple, teal, pink, ...); the percentage (a whole number) is inside each slice of 3% or more, in whichever of the text and background colors reads better on it; the legend is on the right and shows `label [value]` with showData; *since 2026-12-11 (ISSUES 68)* a legend entry longer than 18 em wraps at its spaces onto more lines, and its row is as tall as its lines. A value cannot be negative; the total must be above zero; at most 100 slices.

**Gantt chart** (`gantt`; rewritten 2026-12-07 to read what Mermaid reads): `title`, `dateFormat` with Moment tokens (default `YYYY-MM-DD`; `HH:mm` for times of day, `X` and `x` for seconds and milliseconds since 1970; a date in ISO form is read whatever the format says, as Mermaid does), `axisFormat` with d3's codes `%Y %y %m %d %e %b %h %B %a %A %w %u %H %I %p %M %S %L %s %Q %q %j %U %x %X %Z %%` (the flags `%-d` `%_d` `%0d` are read; default `%Y-%m-%d`, or `%H:%M` for a chart within one day), `section Name`, and tasks `Name : [tags,] [[id,] start,] end-or-duration` (one part is the end, two the start and the end, three the id too, as in Mermaid; more is an error). Tags `done` (grey), `active` (solid accent), `crit` (red outline; solid red when also active), `milestone` (a diamond at the middle of its time) and `vert` (a vertical line across the chart in the accent colour, its name under the chart). The start is a date, `after id [id...]` (the latest end of those tasks) or, when it is left out, the end of the task before; the end is a date, a duration (`30d`, `2w`, `6h`, `90m`, `30s`, `100ms`, `1M` = 30.44 days, `1y` = 365.24 days, also spelled `day`, `days`, `week` ...) or `until id [id...]` (the earliest start of those tasks). An `after` or an `until` may name a task written further down; tasks that wait on each other in a circle are an error; an `after` that names no task, and the first task when it has no start, start today (as in Mermaid). `excludes` takes `weekends`, weekday names and dates (commas or spaces between them); `weekend friday` makes Friday and Saturday the weekend; a task whose end comes from a duration goes on past every excluded day it covers, and excluded days are drawn as faint bands (on charts of at most 400 days). `inclusiveEndDates` makes an end date count as a whole day. `todayMarker off` hides the red line drawn at today. `tickInterval` (a number and `millisecond`, `second`, `minute`, `hour`, `day`, `week` or `month`; months on the first of each) sets the ticks, and `weekday` the day weekly ticks fall on; without it the step is the smallest of 1, 5, 15 and 30 seconds, 1, 5, 15 and 30 minutes, 1, 3, 6 and 12 hours, 1, 2, 5, 7, 14, 30, 60, 91, 182, 365 ... days that leaves room for every tick's label (at most 11). `displayMode compact` puts a task in the first row of its section where it overlaps nothing. A task that ends before it starts is shown as ending at its start. The chart is 44 em wide whatever the span, sections are bands with their names at the left, the name of a task is inside its bar when it fits and right of it when not. `includes`, `topAxis`, `click` and `call` are read and ignored; a chart with no tasks shows its title only.

**Mind map** (`mindmap`; since 2026-12-07): one node a line, its depth given by its indentation (a tab counts four spaces; one root); a node is plain text (a rounded box) or `id[text]` (square), `id(text)` (rounded), `id((text))` (circle), `id))text((` (bang, drawn as a hexagon), `id)text(` (cloud, drawn rounded), `id{{text}}` (hexagon); a quoted label may go on over several lines; `::icon(...)` and `:::class` are read and ignored. The root is an accent circle in the middle; its branches go right and left, each to the side that is shorter so far, each branch in a category color with its children stacked beside their parent and joined by curves.

**Timeline** (`timeline`; since 2026-12-07): `title`, `section Name`, `period : event : event`, and `: event` on a line of its own for more events of the period above. Periods are boxes in a row (in their section's color, or each in its own color without sections) on an arrow of time, their events in boxes below with a dashed line down; a section is a band over its periods.

**User journey** (`journey`; since 2026-12-07): `title`, `section Name`, tasks `Name: score: Actor, Actor` (score 0 to 5). Tasks are boxes in a row under their section's band, with a dot for each actor (in the actor's color, listed on the left); under each task a face (a smile from 4, a frown up to 2) sits higher the happier the score, with the score beside it and a dashed line joining the faces.

**Quadrant chart** (`quadrantChart`; since 2026-12-07): `title`, `x-axis Low --> High` (or one name), `y-axis Low --> High`, `quadrant-1` to `quadrant-4` (top right, top left, bottom left, bottom right), points `Name: [x, y]` with x and y from 0 to 1, then optionally `radius: 12` (px), `color: #ff3300`, `stroke-color`, `stroke-width`, or `Name:::class` with `classDef`. A square of 24 em in the theme's two fills in turn, the quadrant names near the top of each, the axis names under and beside it; a point is an accent dot with its name under it. A place outside 0 to 1 is an error.

**Git graph** (`gitGraph`, `gitGraph LR:`, `TB:` or `BT:`; since 2026-12-07): `commit` with `id: "x"`, `msg: "text"`, `tag: "v1"` and `type: NORMAL`, `HIGHLIGHT` or `REVERSE`; `branch name` (with `order: n`), `checkout name` or `switch name`, `merge name` (with `id`, `tag` and `type`), `cherry-pick id: "x"` (with `parent: "y"` for a merge commit; since 2026-12-10 a merge commit without `parent:`, or with an id that is not one of its parents, is an error, and the label says `cherry-pick: x | parent: y`, ISSUES 140). The config keys `gitGraph.mainBranchName` (default `main`), `showBranches` and `showCommitLabel` (both default true) are read from the front matter or `%%{init}%%`. Every commit has its own column, every branch a dashed lane in its own colour with its name in a box at the start; a merge commit is a ring, a highlighted one a square, a reversed one a dot with a cross; a merge or cherry-pick draws a curve from the other branch. The errors are Mermaid's: checking out or merging a branch that does not exist, making a branch twice, merging a branch into itself or one with no new commits, cherry-picking a commit that does not exist or is on the current branch.

**XY chart** (`xychart` or `xychart-beta`, optionally `horizontal`; since 2026-12-07): `title`, `x-axis "name" [a, b, c]` or `x-axis "name" 0 --> 100`, `y-axis "name" 0 --> 100` (without a range it fits the data), then any number of `bar [..]` and `line [..]` series of numbers (a series may have a name in quotes before the brackets, and a value may be followed by a label in quotes). Bars of several series share a category's slot side by side; lines are drawn over them with a dot at each value. The y axis has round steps. `horizontal` turns the chart so categories run down the left and the bars grow to the right. A chart with no series, a value that is not a number, or a y range whose end is not above its start is an error.

**Requirement diagram** (`requirementDiagram`; since 2026-12-07): blocks `requirement`, `functionalRequirement`, `interfaceRequirement`, `performanceRequirement`, `physicalRequirement` and `designConstraint` with the fields `id`, `text`, `risk` (`low`, `medium`, `high`) and `verifymethod` (`analysis`, `inspection`, `test`, `demonstration`), and `element` blocks with `type` and `docref`; a name may be quoted and may carry `:::class`. Relationships `a - satisfies -> b` or `b <- satisfies - a`, of the kinds `contains`, `copies`, `derives`, `satisfies`, `verifies`, `refines` and `traces`; `direction TB|BT|LR|RL`, `style`, `classDef` and `class`. Keywords are read in any case, as Mermaid reads them. A block is a box with its kind in guillemets, its name in bold and its fields (`ID:`, `Text:`, `Risk:`, `Verification:`, `Type:`, `Doc Ref:`) under a line, wrapped at 22 em; `contains` is a solid line with a circled plus at the container, the others are dashed arrows with their kind as the label. A risk or method outside the lists, an unknown relationship, a block defined twice or left open is an error.

**Sankey diagram** (`sankey` or `sankey-beta`; since 2026-12-07): CSV rows `source,target,value` (a field may be in double quotes, `""` is a quote inside one). The config keys `sankey.showValues` (default true), `nodeAlignment` (`justify`, the default, `left`, `right`, `center`), `linkColor` (`source`, the default, `target` or a color; Mermaid's `gradient` is drawn as `source`), `prefix` and `suffix` (around the values) are read. The layout is d3-sankey's, which Mermaid uses: a node's column is the longest path to it, a node with no outflow goes to the last column, a node is as tall as the larger of its in- and outflow, nodes are moved towards the flows that join them in six passes each way and pushed apart. A flow is a half-transparent band as thick as its value. A label stands right of its node in the left half and left of it in the right half, with the value under the name. A row without three fields, a value that is not a number or is below zero, a flow from a node to itself or round in a circle is an error.

**Packet diagram** (`packet` or `packet-beta`; since 2026-12-07): `title`, then fields `0-15: "Source Port"`, `16: "Flag"` or `+8: "Next"` (the next 8 bits). The config keys `packet.bitsPerRow` (32) and `packet.showBits` (true) are read. A bit is 2 em wide and a row 2 em high; a field that runs past the end of a row goes on in the next; its first and last bit numbers stand above each piece. A field that does not start right after the one before, that ends before it starts, or whose name is not in quotes is an error, as in Mermaid.

**Kanban board** (`kanban`; since 2026-12-07): columns at the outer indentation and their cards indented under them; a column or card is `id[Text]`, `[Text]` or `Text`, and a card may end with `@{ ticket: MC-1, assigned: 'name', priority: 'High' }` (`Very High`, `High`, `Low`, `Very Low`). The config key `kanban.ticketBaseUrl` makes the ticket a link (`#TICKET#` is replaced by the ticket; a click follows it like any address). Columns of 12.5 em stand side by side on panels of one height; a card is a rounded box with its text wrapped, the ticket on the left and the person on the right under it, and a bar on its left in the color of its priority (red, orange, blue, teal). An unclosed `@{` is an error.

**Block diagram** (`block` or `block-beta`; since 2026-12-07): blocks placed left to right in a grid of `columns N` (`columns auto`, the default, puts them all in one row); a block is `id`, `id["text"]` or any flowchart shape (`(...)`, `([...])`, `[[...]]`, `[(...)]`, `((...))`, `(((...)))`, `>...]`, `{...}`, `{{...}}`, `[/.../]`, `[\...\]`, `[/...\]`, `[\.../]`), `id:3` spans three columns, `space` and `space:2` leave cells empty, `id<["text"]>(right)` is a block arrow (`left`, `up`, `down`, `x` for both ways across, `y` for both ways up and down), `block:id:2` ... `end` (or a bare `block` ... `end`) is a group with its own `columns`. Links `A --> B`, `A --- B`, `A -.-> B`, `A ==> B`, `A --x B`, `A --o B`, `A -- "text" --> B` and `A -->|text| B`, chained on one line; `style`, `classDef`, `class` and `:::`. Every cell of a group is as wide as its widest block needs, every row as tall as its tallest; a block fills its cell (a circle stays round), a block arrow is as long as its cell and as thick as its text needs, a group draws a frame. Links are straight lines between the outlines. An unclosed shape, a block arrow with an unknown direction, `end` without a group, a group without `end` or `columns` that is not a number from 1 to 200 or `auto` is an error.

**Radar chart** (`radar-beta` or `radar`; since 2026-12-07): `title`, `axis id["Label"], id2, ...` (on one or more lines), `curve id["Label"]{1, 2, 3}` or `curve id{ axisId: 1, other: 2 }`, `max` and `min` (by default the largest value and 0), `ticks` (5), `graticule circle` (the default) or `polygon`, `showLegend true|false`. Axes run clockwise from the top over a radius of 10 em, one ring per tick; a curve is a smooth closed line through its values (a cardinal spline of tension 0.17, as Mermaid draws it) filled at 30 percent opacity in the category colors; the legend stands on the right. *Since 2026-12-11 (ISSUES 140):* the config's `axisScaleFactor` (the axis lines are that many radii long, 0 to 3), `axisLabelFactor` (the names of the axes stand at that many radii; by default 0.8 em past the end of the axis) and `curveTension` (0 to 1, default 0.17) are read from the front matter or an `%%{init}%%` directive. Fewer than three axes, a curve without a value for every axis or with a value that is not a number, a key that names no axis is an error.

**C4 diagram** (`C4Context`, `C4Container`, `C4Component`, `C4Dynamic`, `C4Deployment`; since 2026-12-07): `title`; elements `Person`, `System`, `SystemDb`, `SystemQueue`, `Container`, `ContainerDb`, `ContainerQueue`, `Component`, `ComponentDb`, `ComponentQueue`, each also `_Ext`, written `Kind(id, "Label", ...)` (a person or system: then a description; a container or component: a technology, then a description); boundaries `Boundary(id, "Label", "type")`, `Enterprise_Boundary`, `System_Boundary`, `Container_Boundary`, `Deployment_Node(id, "Label", "type", "description")`, `Node`, `Node_L` and `Node_R`, each with `{` ... `}`; relationships `Rel(from, to, "label", "technology")`, `BiRel`, `Rel_Back` and the directed `Rel_U`, `Rel_D`, `Rel_L`, `Rel_R` (`Rel_Up` ...), `RelIndex(i, from, to, ...)`; `UpdateElementStyle(id, $bgColor, $borderColor, $fontColor)`, `UpdateRelStyle(from, to, $textColor, $lineColor, $offsetX, $offsetY)` and `UpdateLayoutConfig($c4ShapeInRow, $c4BoundaryInRow)`. Arguments are quoted or plain; other `$name=` arguments and other `Update...` and `Add...` statements are read and not drawn. The layout is Mermaid's: in each boundary, its elements in rows of `c4ShapeInRow` (4), then its boundaries in rows of `c4BoundaryInRow` (2). An element is a box 13.5 em wide (a cylinder for `Db`, a stadium for `Queue`) in the accent (person, system), blue (container), teal (component) or muted (`_Ext`) color with its kind in guillemets, its name in bold, its technology in brackets and its description; a person has a head. A `Boundary` is a dashed frame, a deployment node a solid one, with its name and type. Relationships are straight arrows between the boxes, under them, with the label and technology over everything. An unknown statement, a relationship to an id that does not exist, an id used twice or a boundary not closed is an error.

**Architecture diagram** (`architecture-beta` or `architecture`; since 2026-12-07): `group id(icon)[Title]`, `service id(icon)[Title]` and `junction id`, each optionally `in group`; links `a:R -- L:b`, `-->`, `<--`, `<-->`, a label as `a:R -[text]- L:b`, and from a group's frame as `a{group}:R -- L:b`; `align row a b c` and `align column a b`. The sides of a link say where its far end lies (`R` and `L`: to the right; `B` and `T`: below), so services are put on a grid of 11 by 9 em (14 by 14 with groups) by following the links outwards from the first service, in the order they are written; a part not linked to the rest goes to the right; `align` then straightens a row or column. The icons `database` (a cylinder), `disk` (a double circle), `server` (a rack), `internet` (a circle) and `cloud` (a wide ellipse) are drawn as shapes, any other icon (`logos:...`) as a rounded box with its name; the title stands under the icon. A group is a dashed frame around its services. A link runs at right angles out of the side it names (a bottom side starts under the title) into the other end's side. An unknown id, a link without sides, `in` a group that does not exist, an id used twice or `{group}` on a service in no group is an error.

**Treemap** (`treemap-beta` or `treemap`; since 2026-12-07): an indented tree of `"Section"` lines and `"Leaf": value` lines (a value is a number of 0 or more), either followed by `:::class`; `classDef`; `title`. A section's size is the sum of what it holds. The boxes are cut by d3's squarified layout (as near square as the sizes allow, largest first) in a 40 by 25 em area; a section has its name and sum on a strip at its top and its children inside; a leaf has its name and value in its middle, in the color of its top section, and a box too small for its text shows none. `treemap.valueFormat` takes d3-format's `[$][0][width][,][.N][f|%]` (`$0,0`, `,.2f`, `.1%`, `$.1%`); the default is `,` (thousands grouped). A line without a quoted name, a value that is not a number, or an item indented under a leaf is an error. `diagramPadding` and the other pixel settings are not used.

**Items and color roles.** `ExDItem` (`include/exhaust_diagram.h`): a kind (the shapes `rect round stadium diamond ellipse hexagon parallelogram parallelogram_alt trapezoid trapezoid_alt cylinder subroutine flag double_circle`, `line`, `text`, `wedge`), a fill and a stroke role, a dash (solid, dashed, dotted), heads at the start and the end of a line (`arrow`, `open`, `cross`, `circle`, and for the later types `triangle`, `diamond`, `diamond_filled` and the cardinality marks `one`, `zero_one`, `many`, `one_many`, `zero_many`, `only_one`), a box or an anchor, a stroke width and a text size in em. The roles map to theme tokens: text `text`, muted text and lines `text_muted`, node fill `surface`, node outline and accent `accent`, panel `background_alt`, label background `background`, note fill `highlight`, error `error`, and `EXD_C_CAT + n` the n-th color of the categories (the callout colors in the order given under *Pie chart*), `EXD_C_BEST` (text only) the text or the background color, whichever contrasts more with the fill role the item names, `EXD_C_LINK` the `link` color (the text of a node that is a link), and `EXD_C_CUSTOM + n` (since 2026-12-07) the n-th color the diagram gives itself (`ex_diagram_custom_color`, as RGBA), drawn as written.

## Templates and daily notes (6e-i)

*Since 0.1.0.* `include/exhaust_templates.h`, `src/notes/templates.c`; the commands are in `src/main.c`. **Variables** in a template (and in the template of a daily note): `{{title}}` (the name of the note it goes into, without `.md`), `{{date}}` and `{{time}}` (formatted with `[templates] date_format` and `time_format`), `{{date:FORMAT}}` and `{{time:FORMAT}}` (any Moment format, see *Dates in text*), each with offsets after the name (since 2026-12-07, ISSUES 69): `{{date+1d}}`, `{{date-1w:YYYY-MM-DD}}`, `{{time+90m}}`, `{{date+1M-1d}}`, one or more of a sign, a whole number (up to 6 digits) and a unit, `y` years, `M` months, `w` weeks, `d` days, `h` hours, `m` minutes, `s` seconds (Moment's shorthand); years and months keep the day of the month or take the month's last day, days and weeks keep the time of day on the calendar, hours to seconds add time; the offset counts from the moment the variable shows (a daily note's day for `{{date}}`); a malformed offset leaves the variable as written; and for the note composer (6e-ii) `{{content}}`, `{{fromTitle}}` and `{{newTitle}}`; spaces inside the braces are allowed; anything else, an unknown name included, stays as written; `{{` without `}}` on the same line stays. **Inserting a template** (`templates.insert-template`: a list of the notes in `[templates] folder`, in name order, each with its path below that folder; *since 2026-12-11 (ISSUES 69)* the list has a search box: the words typed (each one, ASCII case ignored, anywhere in the path) leave the matching templates, Up and Down move, Enter inserts the one chosen, Escape asks nothing): the template's properties are merged into the note's own by text surgery and its text is inserted where the cursor is, all as one undo step. *Merge:* the note's own lines are never rewritten; a property the note lacks is appended at the end of its properties as the template wrote it (several lines when it has them); a property both have keeps the note's value, except lists: the items the template has and the note lacks are added (a block list gets `- item` lines with the note's own indent after its last item, a flow list `[a, b]` gets `, item` before the `]`, an empty one takes the template's items in the template's form, a value that is a scalar is not a list and is kept), items are compared without their quotes; a note without properties gets a block `---` ... `---` at its start (after a byte order mark); the closing line may be `...`; Windows line breaks in the note are kept (the lines added use `\n`); a block that has no closing line is not properties. *Text:* the template without its properties block, inserted at the cursor, or at the start of the text after the properties when the cursor is inside them; the caret ends after it. `templates.insert-current-date` and `templates.insert-current-time` insert the date and the time (the formats of `[templates]`) at every cursor.

**Daily notes** (`[daily_notes]`): the note of a day is `<folder>/<date_format of the day>.md`; the format may hold `/` (`YYYY/MM/YYYY-MM-DD` makes folders) and any Moment tokens. A format that gives a name a note cannot have (`:`, `#`, `^`, `[`, `]`, `|`, a backslash, `..`, a name that starts or ends with `/`) makes no note and the status line says so. `daily-notes.open-today-s-daily-note` opens today's note, `open-next-daily-note` and `open-previous-daily-note` the day after and before the daily note that is open (when the open note is not one: tomorrow and yesterday); a note that is not there is made: the folders, then the file, created exclusively so a file that exists (also one that appeared a moment ago) is never replaced or touched, with the text of `template` (a note of the vault, `.md` added when it has no extension; a template that is missing gives an empty note) with its variables filled in: `{{date}}` and `{{title}}` are the day of the note, `{{time}}` the time it was made. A note counts as a daily note of a day when its path follows the folder and the format, the text reads back as a date with the format (`ex_date_parse_format`) and formats to the same text again. Days are calendar days in the system's time zone.

## Unique notes and the note composer (6e-ii)

*Since 0.1.0.* `include/exhaust_templates.h` (unique notes), `include/exhaust_compose.h`, `src/index/compose.c`, the job `QJ_MERGE` in `src/ui/service.c`, the commands in `src/main.c`. **Unique notes** (`[unique_note]`): `unique-note-creator.create-new-unique-note` makes a note named by `prefix_format` (Moment tokens, default `YYYYMMDDHHmm`; the name must be one a note can have: no `/`, `:`, `#`, `^`, `[`, `]`, `|`, a backslash) in `folder` (made when missing; `..` is refused) with the text of `template` (variables as in *Templates and daily notes*, `{{title}}` is the new name) and opens it; if a note of that name exists, `-2`, `-3` ... is added until one is free (a note is never replaced or touched; the creation is exclusive); `unique-note-creator.add-unique-internal-link` makes the note the same way and puts `[[name]]` at every cursor without opening it. **Extract** (`note-composer.extract-current-selection`, `extract-this-heading`): asks for the name of the new note (offered: the first line of the text, or the heading, without the characters a name cannot have, at most 60 characters), makes the note beside the source (never replacing one; a taken or invalid name changes nothing and the status line says so) and replaces the extracted text by what `[note_composer] text_after_extract` says: `link` (`[[name]]`), `embed` (`![[name]]`) or `none`. The new note's text is the extracted text as it is; with `[note_composer] template`, the template's text with `{{content}}` (the extracted text), `{{fromTitle}}` (the source), `{{newTitle}}` and the variables of Templates (a template without `{{content}}` gets the text after it). The section of a heading runs from the heading's line to the next heading of the same or a higher level (or the end), headings being `#` lines outside code fences and outside the properties, found from the cursor (the nearest heading above it); the new note holds the section without its heading line and the link replaces the whole section (with a line break after it when the section had one). Both are one undo step in the source. **Merge** (`note-composer.merge-current-file-with-another-file`): asks for the note to merge into (*since 2026-12-11, ISSUES 70:* picked from a list of the vault's other notes, their paths without `.md`, with a search box: the words typed filter it, Up, Down and Enter pick; it was typed before), asks to confirm unless `confirm_merge` is off, saves the open notes, and then on the service thread: the properties of the merged note are merged into the other's (as a template's are), its text is added at the end after a blank line (or the template's text with `{{content}}` = its text without its properties, `{{fromTitle}}` and `{{newTitle}}` = the name of the note it goes into; the user's own text is never searched for variables), the index learns the new text, and every link to the merged note (wikilinks with an alias, `#heading` or `#^block`, embeds, Markdown links and links in properties and canvases; the parts after `#` are kept, a Markdown link's text is not changed) is made to point at the other note (`ex_retarget_links`: link-safe rename's rewriting, without treating the target as a moved note); only when that has gone well is the merged note deleted by `files.trash_mode` (its tabs close) and the other note opened. A note cannot be merged into itself.

## Slides (6e-iii)

*Since 0.1.0.* `include/exhaust_slides.h`, `src/markdown/slides.c`, the tab in `src/main.c`. The feature `[features] slides` is off by default (*Core plugins*); with it on, `slides.start-presentation` (*Slides: Start presentation*) opens the open note as slides in a tab of its own, next to the note's own tab (a second tab for the same note; closing it ends the presentation). **Splitting:** a note is cut at the lines that hold three or more hyphens and nothing else but spaces (up to three spaces of indent before them); the line before must be blank (or the separator is the first line), so `---` under a line of text is a heading's underline, not a separator, `--`, `***`, `- - -` and `--- text` are not separators and a line indented by four spaces is code. Not looked into: the properties at the start of the note (the first line `---` up to the next `---` or `...`), fenced code blocks (``` or ~~~, closed by a fence of the same character at least as long), `$$` math blocks and `<!-- -->` comments. The blank lines round a slide are cut away (the spaces of its first line stay), a slide with nothing in it is left out, a note with no separator is one slide, an empty note has none (the status line says what to do). **Showing:** one slide at a time, drawn like reading mode (callouts, math, diagrams, pictures, embeds and links work) with the text 1.8 times as large and the page as wide as that makes it; a slide taller than the pane scrolls with the wheel. Keys: Right, Space, Enter, Page Down: next; Left, Backspace, Page Up: back; Home and End: first and last; Escape ends the presentation (closes the tab). The status line shows `Slide n of m` and the keys. Nothing is written: the note is only read. *Since 2026-12-09 (ISSUES 71):* the slides follow the note: text typed in the note while the presentation is open is split again, the slide shown keeps its number (the last slide, if there are fewer), and it is drawn again only when its own text changed. *Since 2026-12-10 (ISSUES 71):* a slide shorter than the pane stands in its middle, top to bottom (`ex_reading_set_vcenter`); a taller one starts at the top and scrolls. Not built: a full-screen window, speaker notes, slide transitions, vertical slides, a slide overview.

## Import (6e-v)

*Since 0.1.0.* `include/exhaust_import.h`, `src/import/` (`import.c` the importers, `html2md.c`, `csv.c`, `zip.c`, `importjob.c` the thread), the command `importer.open-format-importer` (*Importer: Open format importer*), the feature `[features] importer` (on by default) and the settings `[importer]` (a page of its own under *Core plugins*). The command lists the formats; the other applications' importers (Apple Journal, Apple Notes, Bear, Craft, Evernote, Google Keep, Logseq, Notion, OneNote, Roam, Tomboy / Gnote, Airtable) are in the list, muted, labelled *(later)* and cannot be chosen. A choice opens the system's folder dialog (a file dialog for CSV); the import then runs on a thread of its own (`ex_importjob_start`, worker id 10) with a dialog that has *Cancel*; the end is one line in the status bar (*Imported 3 notes and 1 file into "Imported". 2 names already existed and got a number.*) and the explorer shows the new notes (the file watcher and `ex_panels_tree_changed`). `EXHAUST_IMPORT_SOURCE=PATH` and `EXHAUST_IMPORT_FORMAT=N` (the format's number: 0 Markdown, 1 plain text, 2 HTML, 3 CSV, 4 Textbundle) skip the dialogs (a developer's aid).

**What an import never does.** It never replaces, moves or changes a note or file of the vault: every file is written to a temporary name and renamed **without replacing**; a name that is taken (also by a name that differs only in case, on a system that folds it) gets a number, `Name 2.md`, `Name 3.md`, and the report says how many. It never changes the source. Hidden files and folders of the source (`.git`, `.obsidian`, `.DS_Store`) are not imported; a file over 64 MB is left out. Names are made valid: the characters a note name cannot have (`/ \ : * ? " < > | # ^ [ ]`, control characters, `%%`) become `-`, a Windows reserved name gets a `_`, a name is cut at 120 bytes, an empty one is *Untitled*. The destination folder (`[importer] folder`) is made when the first file is written; `.` and `..` in it are ignored.

**The formats.** *Markdown:* a folder; every `.md` and `.markdown` becomes a note with its bytes unchanged (properties, line endings, links), and every other file (pictures, PDFs, ...) is copied beside the notes, in the same folders when `keep_folders` is on. *Plain text:* a folder of `.txt` files, each a `.md` note with the text unchanged. *Since 2026-12-11 (ISSUES 74):* a Markdown or text file that is not UTF-8 is converted to UTF-8 as it is imported: UTF-16 with its byte order mark (either order; the mark is dropped), else Windows-1252 (the bytes it leaves undefined become U+FFFD); a file that is UTF-8 keeps its bytes (a UTF-8 byte order mark included), and the import's report counts the converted notes (`converted`) and names the first. *HTML:* a folder of `.html`, `.htm` and `.xhtml` files; each is converted to Markdown (headings, paragraphs, line breaks, bold, italic, strike-through, highlights, inline code, links, images, lists, nested lists, quotes, preformatted text with its language, tables, rules, superscripts and subscripts; entities decoded, scripts, styles, comments and unknown tags dropped, Markdown's own characters escaped where they would change the meaning); the note is named by the page's `<title>`, else its first `<h1>`, else the file's name; a picture that is a file next to the page (a relative address) is copied into the vault and the link becomes `![[name]]`, a picture on the web stays a link (nothing is fetched). *CSV:* one file; the first line is the headings, every other line a note: the title is the column called `title` or `name` (else the first column), the other non-empty columns become properties (`Name: value`, quoted when YAML needs it, a column heading's special characters turned into spaces), the body is empty (or the importer template). The delimiter is the comma, or the semicolon or tab when the first line has more of those; quotes, doubled quotes, line breaks inside quotes, a byte-order mark and Windows line breaks are read; a row with no title is named `Row N`. *Textbundle:* a folder that holds `.textbundle` folders (or is one) and `.textpack` archives (a ZIP; stored and deflated entries, names with `..`, a leading `/` or a backslash refused, an entry at most 64 MB); the text is `text.markdown`, `text.md`, `text.mdown`, `text.mkd`, `text.txt` or `text.text`, the files of `assets/` are copied into the destination folder and `![alt](assets/x.png)` becomes `![[x.png]]`; the note is named by the bundle.

**Settings `[importer]`** (frozen names): `folder` (string, `Imported`: the folder of the vault the notes go into; empty is the top folder), `note_name` (string, `{{title}}`: the pattern of a note's name), `keep_folders` (bool, `true`: Markdown, text and HTML imports keep the source's folders below `folder`), `template` (string, empty: a note of the vault, `.md` added when it has no extension, that wraps every imported note). **Importer templates** use the template syntax of *Templates and daily notes* (`{{title}}`, `{{date}}`, `{{time}}`, `{{date:FORMAT}}`, with the date and time formats of `[templates]`) plus `{{content}}`, the imported text, and `{{filename}}` (the source's file name without the extension) in the name pattern, and for CSV the column headings (`{{Name}} ({{Age}})`). A template that has `{{content}}` is the whole note (its properties are merged with a row's properties, the way *Insert template* merges: only added lines change); a template without it is put in front of the imported text. The name pattern, with the same variables, is cleaned to a valid name afterwards.

**Not in 0.1.0.** The importers of the other applications (listed as *(later)*); choosing a single file in the dialog (it picks a folder, except for CSV, which picks a file; the importer itself also takes one HTML file or one `.textpack`); other encodings than UTF-8 are not converted (the bytes are copied); attachments in an HTML page that are not pictures are not followed; no preview of what an import will do and no undo (the vault's file recovery does not hold imported notes: nothing existed before them). The tests are `importers` (HTML to Markdown on 14 documents, CSV in four dialects, a ZIP reader written independently, whole imports into a temporary vault, the never-replace rule) and `import_random` (many mutated inputs through the `fuzz_import` target; found a double free in the table handling, fixed), and the libFuzzer target `fuzz_import` runs 60 seconds in CI.

## Format converter (6e-iv)

*Since 0.1.0.* `ex_props_migrate_frontmatter` in `src/index/propedit.c`; the command `format-converter.frontmatter-migration` (*Format converter: Frontmatter migration*, no feature switch). It renames the property keys `alias` to `aliases`, `tag` to `tags` and `cssclass` to `cssclasses` in every note that has the old key, **only when the user runs the command and confirms**: the dialog says that the notes are edited on disk and asks the user to back up the vault first. Only the characters of the key change (a quoted key keeps its quotes; every other byte stays, also in a file with CRLF and a byte-order mark; nothing is reformatted); a note that already has the new key as well as the old one is left alone and counted (*skipped*); keys that merely start with the old name (`tagline`, `aliasing`) are not touched; the vault's recorded type of the old key is copied to the new key when the new key has none. The job runs on the service thread (`QJ_PROPOP` with `i1 = 2`), the answer is one line in the status bar (`Converted: alias 3, tag 2, cssclass 1`). Running it again changes nothing. Test `format_converter`.

## Export to PDF (6e-iv)

*Since 0.1.0.* `include/exhaust_pdfexport.h` and `src/export/` (`pdfexport.c` the layout, `pdfwrite.c` the writer, `fontsubset.c`, `pdfcheck.c` the structure check, `exportjob.c` the thread), the command `app.export-to-pdf` (*Export to PDF...*), the explorer menu of a note and the pane menu (*Export to PDF...*). The options are `[export_pdf]` (page size, landscape, margin, downscale percent, file name as title) and have a page of their own in *Options*.

**How it runs.** The command asks for the file in the system's save dialog (`SDL_ShowSaveFileDialog`; the dialog's own answer arrives as a message, nothing waits for it), adds `.pdf` when the name has no extension, and **asks again before replacing a file that exists**, whatever the dialog did. The note's text is read from disk after the open notes were saved; the service thread shows its embedded notes, bases and query blocks as reading mode does (`QJ_EXPAND` with `i1 = 1`); the interface resolves the names of embedded files to paths (the vault's tree belongs to it); then a thread of its own (`ex_exportjob_start`, worker id 9) lays out and writes the file with the old file kept until the new one is complete (atomic write). A dialog with *Cancel* stays up while it runs and the status bar shows `Exporting to PDF: page n (p%)`; Escape closes the dialog without cancelling. The end is one message: *Exported n pages to FILE*, *Export cancelled. No file was written.* or the reason it failed. The interface never lays out, decodes or compresses anything for an export. `EXHAUST_EXPORT_PDF_TO=FILE` skips the save dialog (a developer's aid, like `EXHAUST_OPEN`).

**Look.** Always the built-in *Exhaust Light* theme (never the user's), Atkinson Hyperlegible 11 pt (times the downscale), the reading view's rules for headings (1.8, 1.5, 1.3, 1.15, 1.05), lists, tasks, quotes and callouts (tinted over white), code (Atkinson Hyperlegible Mono, wrapped at the column's width), tables (columns sized to their content, shrunk to fit, cells wrap, the header row tinted), horizontal rules, footnotes, inline and display math (STIX Two Math glyphs and rules), Mermaid diagrams (drawn as vector shapes, shrunk to the column), pictures (decoded to at most 2,400 pixels on the long side, deflated; a picture taller than a page is scaled to fit one), links to web addresses (link annotations). Audio, video, PDF and canvas embeds, and pictures that cannot be read, become a card with the file's name; pictures on the web are not loaded (a card says so). *Since 2026-12-11 (ISSUES 73):* a callout written folded (`[!note]-`) is its title alone, as reading mode first shows it (everything inside it, a callout inside it included, is left out); `+` and no sign print the text. The dialog shown while the export runs says the page and the share done (*Page 3, 40% done*), as the status bar does. **Pages:** the note is laid out once on one long page of the text column's width and cut into pages at the top of a line, a table row, a picture or a diagram, so none of those is split; a heading stays with the line after it. A4 is 595.28 by 841.89 points; A3, A5, Legal, Letter, Tabloid as usual; landscape turns the page; margins are 56.7 pt (*default*, 20 mm), 28.35 pt (*minimal*) or none; the downscale percent (10 to 200) scales text, pictures and diagrams, not the margins.

**File.** PDF 1.5, one cross-reference table, `/Info` with `Producer (Exhaust)` and the title. *Since 2026-12-09 (ISSUES 73):* the note's headings are the document's **outline** (bookmarks nested by level, each pointing at the heading's place on its page; the reader opens with the outline shown); a note with no heading has none. *Since 2026-12-10 (ISSUES 73):* a link to a heading of this note (`[[#Heading]]`, `[[This note#Heading]]`) is a link to that heading's place in the file (each word of the link is a link rectangle, as for web links); a link to another note's heading, or to a heading this note does not have, is only text. A table with a header row that goes on onto another page draws its header row again at the top of that page (the page has that much less room for the rest; not when the header row is taller than a third of a page). *Since 2026-12-09 (ISSUES 73):* with `page_numbers` on (*Page numbers*, off by default) each page has `n / N` centred in its bottom margin (9 pt, the light theme's muted text; 10 pt from the edge with no margin). Text is real text: each font used is embedded as a **subset** (HarfBuzz's `hb-subset`, glyph ids kept, hinting dropped) as a Type 0 font with `Identity-H` encoding (`CIDFontType2` and `FontFile2` for the Atkinson fonts, `CIDFontType0` and `FontFile3 /OpenType` for STIX Two Math) with a `ToUnicode` map, so the text can be selected, searched and copied (the glyphs of equations have no map). The subset's name is `ABCDEF+Name` (a tag from the glyphs). Content streams, fonts and pictures are deflated with the vendored **zlib** (not miniz: zlib was already in the build). Pictures are DeviceRGB with a soft mask when they have transparency. The file has no JavaScript, no forms, no network references. The output depends only on the note, the options and Exhaust's version.

**Not in 0.1.0.** Characters the built-in fonts do not have print as `?` (CJK, emoji, Arabic and Hebrew need system fonts and shaping: ISSUES 72); no kerning or ligatures; no links to other notes; no running headers; no tagged PDF; no export of a folder or of several notes; pictures are not re-encoded as JPEG, so a PDF of a photo-heavy note is large.

**Checks.** `ex_pdfw_check` (in `pdfcheck.c`) reads back a file Exhaust wrote: the file and trailer markers, every entry of the cross-reference table pointing at its object, the page tree's count, every font embedded, subset and with a ToUnicode map, the images, the text recovered through the maps in reading order, and that no 200 by 200 point rectangle is filled with a dark color. The tests are `font_subset`, `pdf_writer`, `pdf_export` and `export_job`; while this was written, the files were also opened with poppler, pypdf and PDFium (not part of CI).

## Screen reader interface (7h)

Each window of the program (the main window, every pop-out, the vault manager) has its own *accessibility tree* (see `exhaust_a11y.h`) and, through AccessKit, its own connection to the operating system's screen reader interface: AT-SPI on Linux (X11 and Wayland; AccessKit talks to the accessibility bus over D-Bus), UI Automation on Windows and NSAccessibility on macOS (both attached to the native window handle that SDL gives).

- *Costs nothing without a screen reader.* The tree is built only while a screen reader is attached (the system asked for the tree), and then at most four times a second. A program nobody reads does not build it.
- *Threads.* The operating system's calls arrive on its own threads. They never touch widgets: the first tree comes from the latest snapshot kept behind a lock, and actions go into a queue of 64 that the interface thread empties every pass.
- *Actions.* `Click` presses the button with that node id (the same handler as a mouse click; a hidden or disabled button, or a widget that is gone, does nothing); `Focus` gives a focusable widget the keyboard focus. Rows of lists and of the file tree are in the tree (the first 2000 of each) and **since R2 a `Click` on a row presses it**: a list's row is selected and activated as Enter does (`ex_list_press_row`), a file tree's row is selected and opened as Enter does (a folder opens or closes, a file opens: `ex_tree_press_row`); `Focus` on a row does nothing. A row's node id is `(1 << 62) | (list ? 1 << 61 : 0) | (widget id << 16) | row` (it used to be `0x100000000 + widget * 65536 + row` for the tree and `0x200000000 + …` for a list, which met once a widget's id passed 65535: a long session). *Not routed yet:* setting the text of a field and scrolling by the reader.
- *Cost.* The tree finds a node by its id through a hash table that grows with it (`a11y_tree.c`; it was a walk over every node, quadratic: 60,000 nodes took 4.9 s of CPU, now 12 ms), and the pass that removes the nodes of widgets that are gone looks ids up in a sorted array (100,000 widgets: 50 ms for a second pass, was 1.3 s). The tests `a11y_wrapper` bound both by CPU time.
- *Names.* A node is named by its widget's accessible name (or its text); the focused widget is the one with the keyboard focus in that window; the window's node is the root.
- *Windows.* On Windows the adapter is attached before the window is shown (the windows are created hidden and shown after it). On Linux under X11 the window's place is given to the screen reader; under Wayland an application cannot know it.
- *Headless.* Under the dummy video driver the adapter is inert (no D-Bus, no operating system): the queue and the actions still work, which is what the test `a11y_adapters` uses. `EXHAUST_A11Y_ADAPTER=1` makes it real there (the AT-SPI test of CI does), `EXHAUST_NO_A11Y=1` turns it off.

## The tab strip (W2)

*Since 0.1.0.* Every pane's strip (and the right sidebar's) holds its tabs in a box that scrolls sideways, then the *+* button and, from two tabs on, the *Show open tabs* chevron. While the tabs fit, the *+* and the chevron follow the last tab; when they do not, the tab box takes the room and the two sit at the right end. Code: `src/ui/panes.c` (`sync_strip`).

- *Width.* A tab is as wide as its title, never wider than 200 px at 100% (110 px in the right sidebar), as before. When the tabs together are wider than the strip they shrink: the longest titles first, all to the same width, each cut with an ellipsis (a title that is short enough keeps its size), down to a least width of 80 px at 100% (the tab's own width; the close button is 24 px more). The accessible name of a tab always has the whole title.
- *Overflow.* With the tabs at their least width and still no room, the strip scrolls: the mouse wheel over the strip (the vertical wheel too) moves it sideways, and the place is kept while the tabs change. The active tab is always brought into view when it changes (a click, a command, a tab opened or closed); so is a tab that gets the keyboard focus. Nothing is hidden or left out of the accessibility tree: every tab is a button with the name `Tab: <title>`.
- *The list.* The chevron (accessible name *Show open tabs*) and the command `app.show-open-tabs` (*Show open tabs*) open a list of every tab of that pane (or of the active pane, for the command), the active one first selected; choosing one shows it and gives the pane the focus. This is the keyboard route to a tab that is out of sight.
- *By number.* `app.go-to-tab-1` to `app.go-to-tab-8` (`Ctrl+1` to `Ctrl+8`) show the tab of that place in the active pane, `app.go-to-last-tab` (`Ctrl+9`) the last one, `app.go-to-next-tab` and `app.go-to-previous-tab` the next and the previous (they wrap round). A number past the last tab does nothing. All of them are bound since W2. *`Ctrl+Tab` no longer leaves an editor* (it did since 1b-iv, when no command used it): it is *Go to next tab*, as the Commands table has it; the way out of an editor is *Escape* (with one caret), then *Tab*, and the hotkeys screen can move the command to other keys.
- *Dropping a tab* on the strip puts it before the first tab whose middle is to the right of the pointer, also when the strip is scrolled.

## The context menu (W3)

*Since 0.1.0.* A menu of what can be done where the pointer or the caret is: in the note editor (live preview and source mode), in every plain text field and the inline title, and in the reading view. It is the application's popup menu (the one of the explorer), so Up and Down move, Enter chooses, Escape closes, and every entry is a button of the accessibility tree whose name is its label. Code: `src/ui/editor_menu.c` (the menu), `ex_editor_context_at` in `src/ui/editor.c` (what is under the point); the application's part (the dictionary, opening a note, the clipboard) is `ExEditorMenuHost` in `include/exhaust_panels.h`.

- *Opening.* The right mouse button opens it at the pointer; the key `Menu` or `Shift+F10`, or the command `app.show-context-menu` (*Show context menu*, bindable on the Hotkeys page), opens it at the caret of the focused editor (at the top left of the focused reading view). A right click gives the editor the keyboard focus. A right click outside the selection turns the selection into a caret at that place, as other editors do, so the word under the pointer is the one the menu is about; inside the selection, the selection stays. Opening the menu never changes the text.
- *Entries.* In this order, in groups with a line between them. The popup has no disabled entries, so an entry that does not apply is left out:
  1. **Spelling**, only where the wavy line would be (spell check on, a word the checker does not know, not code, math, links' addresses or the other places of *Spell check*): up to five suggestions, each labelled with the word it puts in (choosing one replaces the word as one undo step; none in a read-only editor); *Add to dictionary* (the command `editor.spelling-add-word-to-dictionary` for the word under the pointer: it goes to `.exhaust/dictionaries/custom.txt`); *Ignore* (the word is accepted until the program is closed; nothing is saved, the file is not written).
  2. **Link**, only on a link to a note, a heading, a block or another vault file (`[[...]]`, `![[...]]`, `[text](...)`): *Open link* (the same as a click with Ctrl: it never creates a note) and *Copy link* (the target as written, with `#heading` or `#^block`, to the clipboard). A web address has no entry (a click on it opens it). *Open in new tab*, which the plan of W3 named, is not a separate entry: opening a note always makes a tab of the active pane (or shows the tab that already has it), so the entry would do the same as *Open link*.
  3. **Edit**: *Cut* and *Copy* (with text selected; cut not in a read-only editor), *Paste* and *Paste as plain text* (not in a read-only editor, and only when the clipboard holds something a paste can use: text, formatted text or a picture, `ex_clipboard_has_paste`; ISSUES 100), *Select all*. They do what the keys do (`Ctrl+X`, `Ctrl+C`, `Ctrl+V`, `Ctrl+Shift+V`, `Ctrl+A`).
  4. **Table** (ISSUES 134), in a note that can be edited (not a plain field, the title or a read-only note): where the caret is not in a Markdown table, *Insert table* (the command `editor.insert-table`: an empty table of two columns and two rows at the caret, as a block of its own with a blank line above and below it, and the caret in its first cell; in live preview it is drawn at once, an empty column 4 em wide, and typing and Tab go into its cells: an empty header row is drawn, only the header of the properties table, which holds the marker U+2063, is not); where it is, *Add row above* and *below*, *Add column to the left* and *to the right*, the submenus *Row* and *Column* (move, duplicate, align) and, where they apply, *Delete row* and *Delete column* (red), the same edits as the `table.*` commands of the same names (one undo step each; see *Editing a drawn table (W5)*, *The look of a sheet*). A right click on a table drawn in live preview puts the caret in it, so the table entries are there too.
- *The reading view* has no selection, so its menu is the **Link** group (*Open link*, *Copy link*) when the pointer is on a link to a note, and *Edit this note* (the command `app.toggle-reading-view`).
- *Since 2026-12-11 (ISSUES 100):* a **Format** submenu in a note that can be edited: *Bold*, *Italic*, *Strikethrough*, *Highlight*, *Code*, *Math*, *Comment* and *Clear formatting*, the same edits as the palette's commands (on the selection; with none, the markers go in at the caret). A right click on a drawn block (an equation, a diagram, a picture, the properties) opens the menu with the caret where it was, so the block stays drawn (it showed its source before).
- *Not built:* entries for plugins, a *Look up* or *Search the web* entry (no network), spelling in languages other than English (US), a menu for a tab, and the menu in a pop-out window (popups and dialogs of a pop-out open in the main window or not at all: ISSUES 52).

## Pop-out windows (7g)

A window of the workspace model other than the main one is an operating-system window of its own. It has its own renderer and its own tab strip and panes (the panes of that workspace window; there is no ribbon, no sidebar, no status bar, no banner and no find bar in it); everything else is shared with the main window: the workspace, the notes and their buffers (one buffer for each note, so an edit in either window is at once in the other), the index, the settings and the theme.

- *Opening one.* A tab dragged out of the window (let go outside the panes) or *Open in new window* in a pane's menu moves that tab into a new window. The new window has the size of a new window (`[appearance] window_width` and `window_height`, 7f) and is placed a little off from the main window.
- *Closing one.* The window's close button, or closing its last tab, ends it: its tabs go to the active pane of the main window, and nothing is lost (each note's buffer stays open and is saved as always). Closing the main window ends the program and every other window with it.
- *Session.* Every pop-out is in `session.ini` as `[window.<n>]` with its `x`, `y`, `width` and `height` (screen units; kept up to date while it is moved or resized) and its own tree of panes (see *Layout tree*). At the next start the windows open again. A window that was on a screen that is not there any more opens on the primary screen instead (its middle must be on some screen).
- *Which window is active.* The pane last clicked in is the active pane of the workspace, in whichever window it is: commands (shortcuts, the palette) act on its note, the sidebar panels show that note, and the status bar describes it. A shortcut that is pressed in a pop-out works on the program as a whole.
- *Frames.* Every window is handled on the interface thread by the same loop: all waiting events, then one frame for each window that needs one. A pop-out costs about what a pane of the main window costs, and `ctest -R frame_budget` has a case with two windows.
- *What a pop-out does not have yet.* The pane menu (the three dots), dialogs and the page preview (they would open in the main window), the find bar, and dragging a tab from one window to another. Each is in `docs/ISSUES.md`.
- *Script.* The developer's script of `EXHAUST_SCRIPT` has `window N` (the next events and `shot` are for the N-th pop-out, 0 for the main window) and `closewindow N` (its close button); see `tests/popout_scripts.sh`.

## Shell: status bar, ribbon, zoom, high contrast and window size (7f)

**Status bar.** The line at the bottom of the window. On the left, the last message (a save that failed, a layout saved, a spelling hint) or, when there is none, nothing. On the right, from left to right, only the items that apply:

| Item | Shown when | Text |
| --- | --- | --- |
| Editing mode | the active tab is a note and `[editor] show_mode_in_status_bar` is on | `Live preview`, `Source mode` or `Reading view` |
| Save state | the active tab is a note | `Saved`; `Editing` while there are edits not yet on disk or a save is running; `Not saved` when the last save failed (the text is safe in the journal) |
| File watching | the system gave no change notices and Exhaust looks at the files by polling | `Checking for outside changes by polling` |
| Word count | the feature `word_count` is on and the active tab is a note | as before: `n words, m characters`, or `k of n words, m characters` for a selection |

Each item has an accessible name that is its text, and the bar is a single row that never wraps: when the window is narrower than the items, the left message is cut with an ellipsis first.

**Ribbon.** `[interface] show_ribbon = false` hides the whole ribbon (the commands stay in the palette and on their shortcuts). `[interface] ribbon_items` is a comma separated list of command ids; the ribbon shows the buttons of the commands in the list, in its own fixed order, and an empty list shows all of them. An id this version does not know is ignored and kept. The buttons (id, name, what it does):

| Id | Button | Place |
| --- | --- | --- |
| `quick-switcher.open-quick-switcher` | Quick switcher | top |
| `graph-view.open-graph-view` | Graph view | top (also needs the feature `graph`) |
| `canvas.create-new-canvas` | Canvas | top (also needs the feature `canvas`); a stub until 6a, a working button since then |
| `command-palette.open-command-palette` | Command palette | top |
| `app.toggle-live-preview-source-mode` | Live preview or source mode | bottom |
| `app.toggle-left-sidebar` | Show or hide the left sidebar | bottom |
| `app.toggle-right-sidebar` | Show or hide the right sidebar | bottom |
| `app.change-theme` | Switch between light and dark | bottom |
| `app.open-settings` | Settings | bottom |

The Interface page of the settings has a button *Choose ribbon items*: a list of the nine with `Shown` or `Hidden` before each; choosing one flips it and the list opens again, Cancel closes it. A list that shows all nine is stored as an empty value. The change applies at once.

**Zoom.** `[interface] zoom_percent` is the interface zoom, 50 to 400. The commands `app.zoom-in`, `app.zoom-out` and `app.reset-zoom` (default shortcuts `Ctrl+=` and `Ctrl++`, `Ctrl+-`, `Ctrl+0`; `Cmd` on macOS) move to the next or previous *level* and back to 100; the levels are 50, 67, 75, 80, 90, 100, 110, 125, 150, 175, 200, 250, 300 and 400 percent. From a value between two levels (the slider on the Appearance page writes any whole number) zoom in goes to the next level above it and zoom out to the next level below it. Every change is written to `settings.ini` at once and applies at once, also when it is made on the settings page. (Before 7f the program read the keys `Ctrl+=` and `Ctrl+-` itself and stepped by ten percent; that is gone.)

**High contrast.** `[appearance] high_contrast`: `off`; `on`, which uses the built-in *Exhaust High Contrast Dark* or *Light* (the colour scheme picks which; see the Palette table) instead of the built-in dark or light theme; `system`, which is `on` when the operating system asks for high contrast (Windows: the High Contrast setting; Linux: GNOME's `org.gnome.desktop.a11y.interface high-contrast`; macOS: not detected in 0.1.0, so `system` is `off` there) and `off` otherwise; with `system`, the system is asked again every 3 seconds on a thread of its own, so a change made while Exhaust runs applies within a few seconds (since 2026-12-10, ISSUES 51; `ex_platform_high_contrast_watch`). With high contrast on, the theme file named by `theme` and `accent_color` are **not applied** (they could lower the contrast) and the Theme page says so; the enabled snippets still apply. The change applies at once.

**Size of a window.** `window_width` and `window_height` (400 to 10000, in pixels at 100% zoom) are the size of a window that has no size of its own: the first window of a vault, and, from 7g, a new pop-out window. The Appearance page has a button *Use the size of this window* that writes the current size into both keys.

## Settings screen

*Since 0.1.0 (7a).* The command `app.open-settings` (`Ctrl+,`) opens the settings screen in a tab (view `settings`; at most one). On the left a search box and the list of pages (the *Options* group: General, Appearance, Interface, Editor, Files and links, Keychain; the pages of 7b to 7f are added to the list as they are built); on the right the page, in cards of rows: a name, a line of explanation under it and the control at the right. The page scrolls with the mouse wheel, `PageUp`/`PageDown`, and when the focus moves to a control that is out of view.

- *The pane (ISSUES 133).* The settings fill the pane they are in, as the main text view does: a pane whose active tab has the view `settings` has no tab strip and no pane header (`sync_headers` in `src/ui/panes.c`), so the screen is the whole pane. The tabs and the header return as soon as another tab of the pane is active or the settings tab is closed. The screen brings its own way out: a *Close settings* button at the top of the list of pages (`ExSettingsHost.close`; the application closes the settings tab); *Close current tab* (Ctrl+W) works as before. The pane's other tabs are not shown while the settings are on top (Ctrl+Tab, or closing the settings, reaches them).
- *Which keys.* One page for each section of the `settings.ini` tables above: General is `[general]`, Appearance `[appearance]`, Interface `[interface]`, Editor `[editor]`, Files and links `[files]`. Every key of those sections has a row on its page (a stub key has a disabled row that says it is not in this version); the test `settings_pages` walks the generated table of keys and fails for a key without a row.
- *Controls.* `bool` is an On/Off switch; an `enum` is a button showing the choice that opens a menu of the choices; an `int` or `percent` is a slider with its value shown; `string`, `path`, `list` and `color` are one-line text fields. A change is written at once (write-through, as always) and the program applies it without a restart wherever it already reads the key each frame; a text field is written when you press Enter or leave the field, and a value the key refuses (a color that is not `#rrggbb`) is put back.
- *Search.* Typing in the search box shows the rows of every page whose name or explanation contains the words (case-insensitive, every word must match), each under the name of its page; the box emptied shows the page again.
- *Not on a page.* Nothing in these sections is left off; `config_folder` and `allow_uri_callbacks` carry a note that they take effect when the vault is opened again.
- *Core plugins (7b).* The list *Core plugins* is a page of the *Options* group: one switch for every key of `[features]` (a stub feature, Sync and Publish, has a disabled switch that says it is not in this version), in groups. Below it, in the group *Core plugins* of the page list, one page for each feature that has options of its own: Backlinks (`[backlinks]`), Canvas (`[canvas]`), Command palette (`[command_palette]`), Daily notes (`[daily_notes]`), File recovery (`[file_recovery]`), Note composer (`[note_composer]`), Page preview (`[page_preview]`), Quick switcher (`[quick_switcher]`), Templates (`[templates]`), Unique note creator (`[unique_note]`) and Sync (a stub page). A switch of the list goes through the feature registry, so the feature's menus, panels and commands follow it at once. The test `feature_pages` walks these sections of the table.
- *File recovery page (7e).* Below its two numbers the page has a button row, *Clear history*, which asks for a confirmation and then deletes every automatic snapshot (see *File recovery snapshots*). A row with a button (`EX_ROW_ACTION`) has no setting; the application does what its id says.
- *Hotkeys (7c).* The page *Hotkeys* (in the *Options* group, after Files and links) lists every command of the Commands table in table order: its name, its shortcuts as chips (a chip with a cross removes that shortcut; a chip in red has a shortcut another command has too), a `+` button that waits for the next key press and adds it (Escape cancels; a modifier alone is waited out) and, for a command that differs from its defaults, a *Reset* button. A filter field above the list narrows it by name, id or shortcut, and *Customized only* shows just the commands with a line in `hotkeys.ini`. Only the rows near the view are built (the list has 200 rows). The test `hotkeys` covers the file and chord rules, `hotkeys_screen` the page.
- *Plugins (8b).* The page *Plugins* (in the *Options* group, after Hotkeys) has the switch *Allow plugins* (`[plugins] allow`, off by default), and under it a card for every folder of `.exhaust/plugins` (a plugin with an unusable manifest shows its folder name and the reason): name, version, author, description, the permissions it asks for, one line of status (*Off*, *Running*, *Needs approval again: ...*, *Stopped: ...*, *On, waiting: plugins are not allowed*) and a button *Turn on* or *Turn off*. *Turn on* asks first, listing the permissions; the plugin runs after the user says yes. The cards are built again when a plugin's state changes (the scroll position is kept). The test `plugins_page` walks it.
- *Stubs (8c).* The features of the README that are not in 0.1.0 are rows that are shown, disabled and labelled, and do nothing: *Vim key bindings* (Editor; `[editor] vim_mode` is a stub key, so the settings code refuses to turn it on, like `sync` and `publish`), *Command line* and *Program icon*, *Language* and *Community themes* (Appearance), *Community plugins* and *Web clipper* (Plugins), *Saved secrets* (Keychain), *Sync*, *Shared vaults* and *Publish* (Sync) and the switches of Sync and Publish on the Core plugins list. A stub row's button is disabled, its accessible name says *not in this version* (a switch) or is the button's label (an information row, whose explanation says *Not in this version*), and no stub calls the application or makes a network request; the test `stubs_disabled` walks every such row, and scans `src/` and `include/` for calls that open a connection. The web clipper's folder `extras/clipper/` holds only a README that says it is a stub.
- *Theme (7d).* The page *Theme* of the *Options* group, after Appearance: see "Loading themes and snippets" above.
- *Names.* Each control's accessible name is its row's name followed by its state (`Spell check: on`).

## Typing helpers: smart lists and auto-pairing

**Tab and Shift+Tab** (with `smart_lists`; the shortcuts of the editing table are unchanged): in a list item Tab moves the item, with the lines under it that the selection touches, in by one level (a tab, or `indent_width` blanks as `indent_with_tabs` says) and Shift+Tab moves it out; on any other line Tab types a tab and Shift+Tab does nothing. With `smart_lists` off Tab always types a tab.

Three settings of `[editor]` (all on by default, since 0.1.0) change what a typed key does in source mode and live preview. They never apply in plain fields (the title, the find bar, dialogs), in a read-only editor, to pasted or dropped text, or to IME text (only a key that types exactly one character, and not the text an input method commits: a commit that follows a composition is typed as it is, never paired, wrapped or typed over, even when it is one ASCII character such as `(`). With more than one cursor they are off and the key types as usual. Each is one undo step of its own.

**`smart_lists`: Enter.** On a line that starts (after blanks) with `>` quote marks, a list marker (`-`, `*`, `+`, or a number of up to nine digits followed by `.` or `)`; at least one blank after it) and an optional task box (`[ ]`, `[x]`), Enter with the caret at or after the end of that prefix starts the next line with the same prefix: the same blanks, quote marks and bullet; a number is raised by one; a task box starts empty (`[ ]`); the text after the caret moves to the new line. A selection is replaced. If the line holds nothing after its prefix, Enter does not add a line: a nested item (blanks before the marker) moves out one level (one tab, or up to four spaces, are taken off), a top-level item loses its marker and box, and a quote line loses its `>` marks, so a second Enter leaves a list or a quote. Enter with the caret inside the prefix, on a line with none, or in front matter, a fenced code block, a math block, a comment block or an HTML block is a plain line break. *Since W4:* the caret on the empty last line of a document that ends inside a fenced code block, a math block or a comment block that has no closing line yet counts as inside it, like any other line of it, so the helpers stay out (a `---` that is never closed is not front matter, and the helpers work as in text). *Since W4,* with several cursors Enter works for each cursor by the same rules, one undo step for all: a cursor on a list or quote line continues or leaves it, a cursor on any other line breaks the line; if no cursor is on a list or quote line, or one is in code, it is a plain line break for all. **Renumbering (W4).** A numbered list is kept consecutive when the edit itself changes how many items come before the rest, and only then, and only for the items after the edit that were consecutive before it: after Enter starts a new numbered item, after Enter leaves a list on an empty item, after *Delete line* removes a numbered item, and after Tab or Shift+Tab moves one numbered item. The items it looks at are the *siblings*: the following lines with the same quote marks, the same blanks before the marker and the same delimiter (`.` or `)`), skipping lines indented deeper (children and continuations) and blank lines, and stopping at a shallower line, a line of another kind (a bullet, text) or a different delimiter. A sibling is renumbered when its number is the one that followed in the old sequence (so `1. 1. 1.`, or a list that skips a number, is left as it was from there on); the first number of a list is never changed, except that a numbered item that Tab moves in under an item with no numbered items before it becomes `1.`. The renumbering is part of the edit's undo step and never touches a line that is not a numbered sibling of the item. With several cursors, with a selection of several items or lines, or when an item is moved out and has deeper siblings after it, nothing is renumbered.

**`auto_pair_brackets`.** Typing `(`, `[`, `{`, `"` or (since W4) `'` with nothing selected writes the closing character too and leaves the caret between them, when the next character is the end of the line, a blank or a closing `)`, `]`, `}`; a `"` or `'` also needs a character before it that is not a letter, digit, `"`, `'` or a backslash (so `5"`, `don't`, `it's`, `''` and `\'` are not paired: an apostrophe inside or after a word is an apostrophe, and `'` before a letter, as in `'tis`, pairs only after a blank, a bracket or at the start of a line). A `'` also never pairs when the character before it is a closing quote or bracket, so `(a)'s` types as written.  With text selected, the key wraps it and keeps it selected. Typing a closing `)`, `]`, `}`, `"` or `'` when the next character is the same one moves over it (a `'` only when it was written as one half of a pair: when the character before the caret is not a letter or digit). Backspace between an empty pair (`()`, `[]`, `{}`, `""`, `''`) removes both. Typing `[` in `[|]` gives `[[|]]` and opens the link suggestions, which accept with the closing brackets already there.

**`auto_pair_markdown`.** With text selected, typing `*`, `_`, `~`, `=`, `$` or a backtick wraps it in that character and keeps it selected (so a second `*` makes bold). *Since 2026-12-09:* blanks at either end of the selection stay outside the marks and only the text stays selected (`** beta**` would not be bold); a selection of blanks only is wrapped as it is. With nothing selected, only the backtick pairs: when the character before it is not a backtick, letter or digit and the next one is the end of the line, a blank or a closing bracket; typing a backtick before a backtick moves over it, so three in a row give three; Backspace between two removes both. Not in front matter, fenced code, math and HTML blocks, and not in comment blocks.

## Display and paste settings (editor)

*Readable line length* (`[editor] readable_line_length`, default on). The text of a note is a column no wider than 45 em (720 px at the default text size of 16 and 100% zoom; the interface zoom and the *font size* setting scale it, so the number of characters in a line stays about the same, ISSUES 87), centered in the pane; the inline title above it lines up with the column, and with the text when *Line numbers* are on (it starts where the text does, not where the numbers do). In reading mode the page was always this wide; now off lets it, and the editor's text, take the whole width of the pane. A pane narrower than the column shows no margin.

*Line numbers* (`line_numbers`, default off). Source mode and live preview show the number of each line left of its text, in the faint text color (the caret's line in the muted color); a line that wraps shows its number on its first row; a folded line hides its rows as it always did. The room for the numbers grows with the number of lines (at least two digits), and the text wraps in what is left.

*Indent guides* (`indent_guides`, default on). A thin line in the border color is drawn, in the first row of a line, at the start of each level of indentation the line is inside: one for each tab, and one for each `indent_width` blanks, at most eight.

*Strict line breaks* (`strict_line_breaks`, default off). Reading mode, slides and export: off shows a single line break inside a paragraph as a line break (as the Markdown of notes is usually written); on follows CommonMark, where it is a blank. Two blanks at the end of a line, or a backslash, are always a break. The files are not changed. *Fixed 2026-12-10:* the reading model kept a single line break, but the reading view and the PDF export drew it as a blank, so with the setting off lines still ran together on the page; they are drawn as line breaks now (test `display`).

*Paste a link over selected words* (`paste_url_on_selection`, default on). A paste (not *Paste without formatting*) of one web address (`http://`, `https://` or `mailto:`, no blanks) while words on one line are selected, in source mode or live preview, writes them as `[the words](the address)` and puts the caret after it; the words are kept as the link's text and the paste is one undo step. With nothing selected, or with a selection over more than one line, or one that is a link already (it starts with `[`), the address is pasted as it is.

*Paste HTML as Markdown* (`paste_html_as_markdown`, default on). A paste (Ctrl+V; not *Paste without formatting*) whose clipboard also holds `text/html`, in source mode or live preview, pastes that HTML as Markdown (the importer's converter, `ex_html_to_markdown`: headings, emphasis, links, lists, tables, code, pictures as links) instead of the plain text. Formatted text of more than 512 KB is pasted as its plain text. A paste with no HTML is as before. Headings are not renumbered and nothing is fetched from the network.

*New note location* (`[files] new_note_location`: `vault`, `folder`, `same_folder`, `subfolder`; `new_note_folder`). The command *Create new note* makes the note in the top folder, in the folder `new_note_folder`, in the folder of the open note (the top folder when none is open), or in a subfolder called `new_note_folder` of that folder (the folder of the open note when the name is empty or unsafe: no `..`, no leading `/`, no `:` or `\`). The folder is made when it is not there; the note is written when something is typed in it. A new note made from the explorer's menu is made in the folder it was asked in.

*Stubs (settings pass after 8c; the list checked against `src/ui/settings_rows.c` on 2026-12-12).* These keys are stored but the program does not read them, so their rows show a disabled *Not in this version* button: `language`, `startup_notice`, `command_line`, `hardware_acceleration` (General), `app_icon`, `translucent_window` (Appearance), `native_menus`, `window_frame`, `settings_in_new_window` (Interface), `rtl`, `spellcheck_languages`, `vim_mode` (Editor), `config_folder` (Files and links). Since this list was first written, the fonts (`font_interface`, `font_text`, `font_mono`, `quick_font_size` and the theme's `fonts.*`: W7), `always_focus_new_tabs`, `link_format`, `use_wikilinks` and `delete_attachments` (W8) have been built and are read.

## Rendered blocks in live preview

*`[editor] live_preview_blocks`* (default on; needs live preview and soft wrap, so not in source mode and not in a pane that does not wrap). While no caret and no end of a selection is in it, each of these blocks is drawn as the reading view draws it, in the width of the text, and takes the height of the picture (in whole rows):

- a **table** (any Markdown table), a **`$$` block** of two or more lines (an equation), a fenced **`mermaid` block** with its closing fence, a **picture or embed on a line of its own** (`![[a.png|200]]`, `![[Note]]`, `![alt](a.png)`; the same cards and quotations as the reading view: audio, video, PDF and canvas are cards), and the **properties** (front matter) as a two-column table of the first-level keys (a list's items joined with commas; nested maps are shown as the text on their key's line).

A caret or either end of a selection that is on one of its lines shows its source (all of its lines) as live preview does anywhere (a **table** is the exception since W5: see *Editing a drawn table*); a click on a link or a card inside a drawn block (a wikilink in a table cell, a picture's link, an audio, video or PDF embed) does what it does in reading mode and leaves the block drawn; any other click on a drawn block puts the caret in its source (in the first property line for the properties), and keys that move the caret past it land on its first line. A selection that spans a block from before it to after it keeps it drawn. Nothing about the text changes: a block is only a way of drawing its lines, the lines after the first are hidden as a fold hides them, and find, spell check and line numbers act on the text as ever. A block that is unfolded into source is never changed by being drawn.

*`properties_in_document`* (`visible`, `hidden`, `source`): `visible` draws the properties as above, `hidden` draws nothing for them (a caret on them, or on the first line of the note when they start the note, shows the text), and `source` shows the YAML as text. **Since W6a** reading mode follows the same setting for the page of a note: `visible` makes the properties the page's first block, the same two-column table (a list's items joined by commas; nothing when the note has no properties), `hidden` leaves them out, `source` shows the YAML as a code block. A page that is not a note's own (the slides, a plugin's pane, an embedded note, the PDF export) shows none. *Since 2026-12-10 (ISSUES 107 c):* a value that is a wikilink (`related: "[[Note]]"`, an alias too) is drawn in the table as a link a click follows; before, its brackets were dropped with a flow list's and it showed as plain text.

Not built: equations and diagrams drawn inline in a paragraph, a find match or a selection highlighted *inside* a drawn block's picture (the block is tinted: see below), and the properties' types (icons, date pickers). **Since W5:** a drawn block that a selection spans from before it to after it, or that holds a find match, is tinted with the selection colour (a find match: the highlight colour) over its whole picture, so the user can see it is part of the selection or the match; moving the caret *up* into a block from below lands on its last line (down, on its first), and the caret then goes through its lines one by one; with *Line numbers* on, a drawn block shows the number of its first line at its top and, when it has more than one line, the number of its last line at its bottom, so the numbers around it do not jump unexplained. A block's height is measured when it first comes near the window and estimated (one row for each of its lines, at most twelve) until then, so a long note may shift a little as blocks are measured.

## Editing a drawn table (W5)

*Since 0.1.0.* A table drawn in live preview (see *Rendered blocks in live preview*) can be edited where it is drawn. While **one caret, or one selection that starts and ends in the same cell,** is in a cell of the header row or of a body row, the table stays drawn (its rows and height do not change) and that cell, the *active cell*, shows its own Markdown source in place of the drawn text: left aligned, clipped to the cell, scrolled sideways to keep the caret in view, with a focus ring in the accent colour, the caret and the selection. Every other cell stays drawn. Typing, deleting, undo, redo, cut, copy and paste work on the text of that cell through the document as anywhere else, one edit at a time; **what is written to the note is only what the user typed**, in the cell's own place between its two pipes (the table is not rewritten, aligned or padded). Code: `src/ui/editor.c` (the section *table cells*), `ex_table_row` in `src/ui/editor_table.c` (where the cells of a row are), `ex_readingview_cell` in `src/ui/reading_view.c` (where a cell is drawn).

- **When the source shows instead.** As before, the table shows its source (all of its lines) when: the caret is on the delimiter row (`| --- | --- |`) or anywhere that is not in a cell (before the leading pipe, after the closing pipe: the caret is moved to the nearest cell first), a selection spans more than one cell or line, there is more than one cursor, or the drawn table and the source do not line up (a row that is not a table row of the same shape, a table in a quote or a list item, a table whose header row is empty and so is not drawn, a row with more than 64 cells or a line over 4,000 bytes). Then it is source mode for that table, with nothing else changed.
- **Where the caret goes.** A click in a cell puts the caret in that cell, at the character nearest the click, measured on the cell's source text; a double click selects the word and a triple click the cell's text; a drag inside the cell selects within it; shift or Alt with the click, and a click on a link or a card in a cell, work as they did (a click on a link follows it and leaves the table drawn). A caret that is put in a table by anything else (a search result, the outline) is in its cell the same way.
- **Keys** (the table is edited only through its cells; the keys below apply to the active cell and to nothing else): *Tab* moves to the next cell, *Shift+Tab* to the previous one (wrapping to the next row or the previous one); *Tab* in the last cell of the last row adds a row below (the command *Table: Add row below*, one undo step) and goes to its first cell. *Enter* moves to the cell below (in the header row, to the first body row); in the last row it adds a row below and moves to the same column of the new row. *Up* and *Down* move to the cell above and below in the same column; *Up* in the header row moves the caret to the end of the line above the table, and *Down* in the last row to the start of the line below it (nothing happens when there is no such line); with *Shift* they extend the selection and the table shows its source. *Left* at the start of a cell's text moves to the end of the previous cell (the previous row's last cell for the first cell), *Right* at the end of the text to the start of the next; *Home* and *End* go to the start and the end of the cell's text. The caret goes to the *end* of the text of the cell it enters by Tab, Enter and Up or Down. *Backspace* and *Delete* (and the word and to-the-line-edge variants) stop at the edges of the cell: they never remove a pipe or join two cells. *Escape* does nothing special. *Delete line* removes the row's whole line as before.
- **What is typed.** A line break (Enter has a meaning of its own above; a pasted or committed text may hold one) becomes a space, and a `|` becomes `\|` (a pipe would make a new cell); a pasted text is changed the same way. Everything else is typed as usual, including the typing helpers (brackets, `[[` and the link list). An input method's composition is not drawn in the cell until it is committed (not built).
- **The look of a sheet (since 2026-12-06, the owner's request).** A drawn table (in live preview and in reading mode) is a grid: a line at every column edge as well as under every row, and the header row shaded with `colors.surface` (its text stays bold, also in the active cell). While a cell is active the rest of its row and its column are tinted with `colors.selection` at a low alpha, and two strips appear: one under the table, as wide as it (a `+`: *add a row* below the last one, the caret in its first cell), and one right of it, as tall as it (a `+`: *add a column* right of the last one, the caret in its header cell; only where the page has room for it). The editor keeps 1.6 em under a table it can edit, so the strip never covers the next line; a read-only note has neither the strips nor the room. A right click on a drawn cell makes it the active cell first (a right click on selected text keeps the selection), so the menu is about that cell: *Add row above*, *Add row below*, *Add column to the left*, *Add column to the right*, the submenus *Row* (*Duplicate row*, *Move row up*, *Move row down*) and *Column* (*Duplicate column*, *Move column left*, *Move column right*, *Align left*, *Align center*, *Align right*), and *Delete row* and *Delete column*; each entry is the `table.*` command of the same name, listed only where it applies, one undo step.
- **Cost.** Nothing is laid out again for a table that is not being edited; the active cell is drawn from its own text, not through the reading view; an edit rebuilds the picture of the one table it is in.

*Table cells (ISSUES 109).* A table, in live preview and in reading mode, is laid out in the width of the page. A column is as wide as its widest cell; if the table is wider than the page, **each column keeps its widest word whole and the rest of the width is shared in proportion to what each column still wants** (a short key column is not squeezed together with a long value column). A cell that does not fit on one line **wraps inside its column** (left-aligned, from the top of the cell); a row is as high as its tallest cell and every cell of it has that height; a cell that fits keeps its alignment (left, centre, right). A word wider than its column is cut at the column's edge. While a wrapped cell is the active cell (W5) or the properties' edit box is open over it, its text is shown on one line over the whole cell. A cell with a `<br>` is still drawn on one line.

*The delimiter row* (`| --- | :-: |`) is not drawn, so no click or key reaches it from the drawn table: its alignment is changed by the commands *Table: Align left*, *center* and *right*, or in source mode. *Not built (W5):* adding or removing a column from the drawn table by the mouse (the commands *Table: …* work on the caret's table), dragging a cell border to resize a column, a cell that is taller than one row (the drawn rows are one line high, as in the reading view), the composition of an input method inside the cell, and editing the properties and the other blocks (equation, diagram, picture) in place: their source shows, as before.

## Editing the properties where they are drawn (W6)

*Since 0.1.0, built in steps: **W6b** (this text up to "Later in W6") and then W6c to W6e.* The properties of a note that live preview draws as a table (`properties_in_document = visible`; see *Rendered blocks in live preview*) are edited where they are drawn. The table keeps its look; the YAML is still changed only by the text edits of the properties engine (`ex_prop_text_set` and `ex_prop_text_remove`: the lines of **one** property are replaced, no other byte of the note moves, nothing is reformatted). Editing in place needs front matter that is valid YAML whose first-level keys are the table's rows, in the same order; otherwise the table is drawn as before and a click puts the caret in the source (the old behaviour).

- **What a click does.** A click in a *value* cell edits that value: a **checkbox** property toggles at once (`true` to `false` and back); every other kind opens an **edit box** over the cell (its text is the value as the YAML holds it: a list's items joined with `, `, a link as `[[Note]]`, a date as `2026-12-04`). A click in a *key* cell, or anywhere in the table that is not a cell, shows the properties' source with the caret in it, as before. A click on the **×** that stands right of the table, in line with a value, removes the property (one undo step). The last row of the table is **Add property**: a click asks for a name in an edit box; on Enter the property is added (as text, empty) at the end of the front matter and its value box opens.
- **The edit box.** It is an ordinary text field of its own (arrows, selection, Home/End, the clipboard, undo inside the box and an input method all work as in a plain field), drawn over the cell with the accent border, as wide as the cell (at least 12 em) and as many rows high as the text wraps to. It is not part of the note until it is committed. *Enter* commits; *Escape* throws the box away; *Tab* commits and opens the value below (after the last property, the Add row), *Shift+Tab* the one above; a click anywhere else commits (a click that would not commit, because the value is not valid, closes the box without a change). A value that does not fit the property's type (a number that is not one, a date that is not `YYYY-MM-DD`, a date and time that is not `YYYY-MM-DDTHH:MM`, a name that is empty, already used, or not a key; an empty value fits every type and clears it) is not committed: the border turns to the error colour and the box stays until the text is fixed or Escape is pressed. A line break in the box is a space, except in a list, where it separates items like a comma.
- **Types.** The type is the vault's (`.exhaust/types.ini`, set by the user in the properties panel) and else the type read from the value. A list or links property is edited as chips (below). Text typed into a property of another type than the text of the box's value is written as the property's type when it fits and as text when the property has no type of the vault's and it does not fit.
- **Chips (W6c).** The box of a **list** or **links** property shows its items as chips (a rounded label with the item and a ×) that flow from the left and wrap to the box's width, and a field after the last chip for the next item. A comma or a line break in what is typed or pasted ends an item (`a, b, c` is three chips; what follows the last comma stays in the field); *Enter* with a word in the field makes it a chip and keeps the box open, *Enter* with nothing in it commits; *Backspace* in an empty field takes the last chip out; a click on a chip's × takes that item out; *Tab*, *Shift+Tab* and a click elsewhere commit the chips and what is in the field (a word still there is an item); *Escape* throws all of it away. An item already in the list is not added twice, and an empty one is not added. Nothing is written until the commit, and a box opened and closed with no change leaves the note as it was. The items are written as the properties engine writes a list: a list that was written on one line (`tags: [a, b]`) stays on one line, and a block list stays a block list (ISSUES 108).
- **Calendar (W6d).** The box of a **date** (`YYYY-MM-DD`) or **date and time** (`YYYY-MM-DDTHH:MM`) property has a month calendar under it (over it when there is no room below), made by the module of `include/exhaust_calendar.h` (`src/ui/calendar.c`; the daily notes' calendar, D7, is to use it too): the month and year with an arrow on each side, the names of the days, six weeks of days (the days of the months before and after are faint; today has a ring; the day in the field is filled with the accent colour; `ex_calendar_set_marks` puts a dot under days that have something in them), and the buttons *Today* and *Clear*. A **press on a day** writes it into the field: a date is then committed and the box closes; for a date and time the time that was in the field stays (`T00:00` if there was none) and the box stays open for the time to be changed, *Enter* committing it (a day of the month before or after the one shown is picked too). The **arrows** change the month shown only. A **click on the month's name** shows the twelve months of the year (*Jan* to *Dec*, the month shown ringed, the month of the selected day filled); the arrows then move a year, and a click on a month shows its days (since 2026-12-07, ISSUES 110 b). The day, month, arrow or button **under the pointer** is drawn in `colors.surface_hover` (ISSUES 110 c). *Today* is today's date (a date and time: with the time now); *Clear* empties the field and commits (an empty value clears the property). *Up* and *Down* in the field move the date a week back and on, *Page Up* and *Page Down* a month (from today if the field holds no date), writing it into the field; typing a date in the field moves the calendar to it, and text that is not a date leaves no day selected. The weeks start on the day `[general] first_day_of_week` names (Sunday by default). The calendar is not part of the note: nothing is written until the date is committed, by a press on a day, *Enter*, *Tab* or a click elsewhere, as for any box. **Not built (W6d):** the calendar in the accessibility tree (ISSUES 110 d).
- **Suggestions (W6e).** The box offers what the vault already uses (`include/exhaust_propsuggest.h`, `src/index/propsuggest.c`; the index is read on the service thread, job `QJ_PROPSUGGEST`, and the box asks the snapshot from memory every frame it is drawn, so nothing waits for the index). A list under the box shows up to eight rows, each with the name's type or the number of notes that give the value: **the Add row's name box** offers the names the vault uses that the note does not have (all of them, most used first, until something is typed; then those that start with what is typed, then those that contain it, blind to case and, since 2026-12-09 (ISSUES 114 f), to accents and to case beyond ASCII: `cafe` finds `Café`, `gross` finds `Größe`); **the value box of a text or a list** offers the values the vault gives that name (a list's items one by one; the tags of the property `tags` or `tag` include the tags written in the notes' text; values that differ only in case count together and are spelled as most notes spell them), not the chips the list has. Only the useful values are kept for a name: at most 60, and only those that more than one note gives unless the name has 12 values or fewer (a title that is different in every note is no help). Dates, checkboxes and numbers have no suggestions (a date has the calendar). What is typed being all there is to offer, the list hides. *Down* and *Up* choose a row (a row is not chosen until one of them is pressed; *Down* after the last row, and *Up* before the first, leave the list); *Enter* or *Tab* with a row chosen takes it: a name or a text fills the field and the box goes on as if *Enter* had been pressed, a list's value is a chip (the box stays on *Enter*; *Tab* then commits); a click on a row does the same (a name or a text is committed, a chip is added). **A name the vault already uses brings its type:** a checkbox is added as `false` and has no value box, a list is added as an empty list and its box opens as chips (with the vault's items offered), a date, a date and time or a number is added empty and its value box is the type's (the calendar, or a field that takes a number). The type of the property is the vault's `types.ini` if it has one, else the most common type among the notes. No setting turns suggestions off (they follow *Live preview blocks*); a vault the index has not read yet offers nothing until it has. *Since 2026-12-10 (ISSUES 114 a):* a value the box writes is offered at once (added to the snapshot in memory, `ex_propsuggest_learn`) until the next snapshot from the index has it.
- **One undo step.** A commit, a toggle, a remove and an add are each one `ex_doc_apply` that changes only the bytes that differ (a common prefix and suffix are kept), so the caret and the other cursors keep their places, the note's journal and autosave see an ordinary edit, and one undo takes it back.
- **Cost.** Nothing is laid out for the box except while it is open; the mapping of rows to properties is made once for each version of the block's text (one libyaml pass) and kept.
- **In view (2026-12-11, ISSUES 107 e).** A box opened over a cell that the top or bottom of the view cuts scrolls the note so the whole box is in view (its top first when it is taller than the view).
- **Keyboard and screen readers.** Once a box is open it takes the keys, but a drawn cell is opened only by a click. The other routes to the same edits work as before: a caret in the properties' source (it shows while the caret is in it, or with `properties_in_document = source`), the *Properties* panel and the command *Add file property* (`Ctrl+;`). **Not built (W6b):** a keyboard way into the drawn cells, and the box in the accessibility tree (ISSUES 107).

*Not built:* renaming a property by its key cell (the properties panel and the command do it), a property whose key is not a plain first-level key, dragging rows to reorder, adding properties to a note that has no front matter from the page (the panel's *Add property* does).

## Links the way you ask (W8)

*Since 0.1.0.* Four settings of `[files]` decide how links are written and what a new tab and a deleted note do. They apply to **links Exhaust writes for you**; a link you type, and every link already in a note, is never rewritten by them (a rename keeps the style of each link it changes, as before).

**`use_wikilinks`** (default on). *Add internal link* and *Add embed* (the commands and the slash entries) follow it: on they write `[[ ]]` and `![[ ]]` round the selection (ISSUES 119 d); off, `[ ]()` and `![ ]()` with the selection as the text. On: `[[Target]]`, `![[Target]]` for a picture, audio, video or PDF, `[[Target|alias]]`. Off: Markdown links, `[Note](Note.md)`, `![](image.png)` and `[file.ext](file.ext)`. The link text of a Markdown link is the alias, else the note's name (a note's file name without `.md`, any other file's with its extension); an embed has none. A heading or a block follows the destination as in a wikilink (`Note.md#Heading`, `Note.md#^id`). The destination is written percent-encoded (`%20` for a blank, and `%`, `(`, `)`, `<`, `>`, `#`, `?` and control characters likewise; other bytes as they are).

**`link_format`** (default `shortest`). What the target names, for both kinds of link (a note's `.md` is left out of a wikilink and kept in a Markdown link):
- `shortest`: the file name alone when no other file of the vault has the same name (compared by the name key: NFC and case folded; a note without `.md`, any other file with its extension); else the shortest tail of the path that no other file's path ends with (`Sub/Note`, then `Folder/Sub/Note`); the whole path from the vault at worst.
- `absolute`: the path from the vault (`Folder/Sub/Note`).
- `relative`: the path from the folder of the note that holds the link. A **Markdown link** may go up (`../Other/Note.md`: the resolver and the link-safe rename know it). A **wikilink** is never written with `../` (wikilinks are found by name or by the end of a path, not placed): a target in the note's folder or below it is `Note` or `Sub/Note`, and a target that needs `../` is written as the path from the vault. Whatever a format writes is checked against the rules of *Links resolve* (`ex_linkfmt_resolve`): if the text would find another file, the path from the vault is written instead.

**Where Exhaust writes a link:** the list that opens after `[[` (and the one after `](`, which takes only `link_format`), a file dropped on a note, a picture pasted into one, *Insert attachment*, *Note composer: Extract* (the link or embed left behind), the Backlinks *Link* button on an unlinked mention, *Unique note creator: Add a unique note link* and the name in the PDF viewer's *Copy link to selection* (that link is always a wikilink: its `#page=` part is not a Markdown destination). **Not covered:** the format commands *Add internal link* and *Add embed* (they type the brackets around the selection), a link an importer writes (imported notes keep the `![[...]]` embeds of their copied assets) and `[[` suggestions for aliases written in Markdown form (an alias hit is `[alias](Note.md)` when wikilinks are off).

**The `[[` list with wikilinks off.** (A heading or block of the very note you are writing in, `[[#Heading`, is written `[Heading](#Heading)`, the target encoded, since 2026-12-06; with wikilinks on it stays `[[#Heading]]`. **A click on a link to the same note** (`[[#Heading]]`, `[[#^id]]`, `[Heading](#Heading)`) moves to it since 2026-12-07: in editing the caret goes to the heading's start, or to the start of the block's line, and the text scrolls to it; in reading mode the page scrolls to the heading (headings only); the match ignores case and the target is %-decoded; an unknown name says *No such heading or block in this note.* in the status bar.) The two brackets already typed (and the closing pair the editor wrote with them) are replaced by the whole Markdown link, with the note's name or the alias as its text; the caret is after it. A target found by a heading or a block gives `[Note > Heading](Note.md#Heading)` (the link text is the note's name, ` > `, and the heading or `^id`).

**Following a link (W8).** A click, a Ctrl+click, the context menu's *Open link* and an unresolved graph node find the file by the same rules as the index, now in memory over the explorer's tree (`ex_linkfmt_resolve`): a wikilink by name or by the end of a path, the folder of the note that holds the link first, then the shorter path, then the path that sorts first; a Markdown link as a path from its note's folder (`../` allowed), then from the vault, then as a name. (Before W8 a click found a note by its name only, the first in the explorer's order, and a Markdown link or a path to a note in another folder could be reported as missing.) Aliases are still found by the index only (ISSUES 119).

**Clicks on links and task boxes (GitHub issues 4, 6, 7; ISSUES 131, 132).** *Live preview:* a plain click on a drawn wikilink, Markdown link or web address (`[text](https://...)`, a bare `https://...`, `<https://...>`, `mailto:`; since 2026-12-10 a web address opens in the system's browser, as in reading mode, where before it only placed the caret; not on an embed or a picture) follows it, on release and only if the pointer did not move more than 4 px (a press that moves is a selection that starts there); the caret stays where it was. A link whose source is shown (a caret or selection touches it) is edited by a click, not followed. *Since 2026-12-10:* a link to a heading or block of another note (`[[Note#Heading]]`, `[[Note#^id]]`, a click or *Follow link under cursor*) opens that note there, the heading near the top of the view; before, the note opened at its top. Ctrl (Command on a Mac) and click follows in every mode, and is the only click that makes a note that does not exist; a plain click on a missing note only says so. *Task boxes:* a click on a drawn task box (`[ ]` or `[x]`, in live preview on a line no caret touches, and in reading mode) flips it: only the state byte changes (`[ ]` to `[x]`, `[x]` or `[X]` to `[ ]`, any other mark to `[x]`), as one undo step, through the note's text like any other edit (so it is journaled and saved as typing is). In reading mode a box is a span of kind `EX_RSK_TASK` whose target is `N:S`, the box's number in the text and the state it was drawn in; a box whose text no longer says that state is left alone. *The title:* the inline title keeps no selection once it loses the focus.

**Tabs and clicks (ISSUES 129, 127, 29).** *A tab is drawn four spaces wide* wherever text is shaped (the editor, lists, labels): a tab character used to be a zero-width control, so a line or a list item indented with Tab changed in the file and did not move on the screen. Every tab is the same width (4 spaces, `EX_TAB_SPACES` in `src/text/shape.c`; it is not a tab stop, and `indent_width` does not change it yet). *A series of clicks* (a double click selects a word, a triple click a line) goes on only if the next press comes within 400 ms, is of the same button in the same window and lands within 5 px (times the window's pixel density) of the last press (`ex_click_next`, `include/exhaust_input.h`); a click elsewhere is a new single click. *The title:* a name typed in the inline title is made (the note is renamed) when Ctrl+E changes the mode, as it is when the title loses the focus.

**`always_focus_new_tabs`** (default on). A note that a link, the graph, a canvas card or a base opens in a tab that was not open comes to the front. Off: the tab is made behind (it is in the strip, the active tab and the keyboard focus stay). Opening from the explorer, the quick switcher, the command palette, a search result, a bookmark or the outline always shows the file (you asked to see that one). A tab that is already open is always shown.

**`delete_attachments`** (default `ask`). When **one note** is deleted from the explorer (*since 2026-12-11, ISSUES 119 e:* or a **folder**, then for all the notes inside it, listing only files outside the folder that no note outside it links: what is inside goes with the folder), the attachments that only that note used are found first: files (not notes, canvases or bases) that the note links or embeds, that no other note links, and whose name no canvas or base mentions (a `.canvas` or `.base` file that contains the file's name keeps it: Exhaust does not parse them for this). `never`: only the note goes. `always`: the note and those files go, to the place `trash_mode` says. `ask`: a question lists them (at most 8 names, then a count) with *Delete them too* and *Keep them*; the note's own delete question (`confirm_delete`) comes first, and a note with none of these files is deleted as before. The search runs on the service thread (`QJ_ATTACHED`); nothing is deleted before its answer arrives.

**Insert attachment** (`editor.insert-attachment`). With the caret in a note that is open for editing, the system's file dialog opens (several files may be chosen); each file is copied into the vault where `attachment_location` says (never replacing a file) and linked at the caret, as a dropped file is. `EXHAUST_INSERT_ATTACHMENT` names a file to use in place of the dialog (a developer's aid, as `EXHAUST_IMPORT_SOURCE` is).

*Where the pieces are.* `include/exhaust_linkwrite.h`, `src/index/linkwrite.c` (`ex_linkfmt_link`, `ex_linkfmt_target`, `ex_linkfmt_resolve`, `ex_link_url_encode`); the list of every file of the vault is the argument (`ExLinkFiles`), built from the explorer's tree on the interface thread and from the index on the service thread; `ex_index_attached_only` (`src/index/links.c`) finds the attachments of a deleted note.

## View state that stays (W9)

*Since 0.1.0.* Three things a reader sets while reading stay where they were put: the search in a page, the folds of an editor and the folds of the callouts of a page.

**Find in reading mode.** `app.search-current-file` (`Ctrl+F`) in a note's reading view (*since 2026-12-11, ISSUES 120 c:* also on the slide shown by *Slides* and on a plugin's page; the slides are searched one slide at a time, the one shown) opens the same find bar as in the editor (its count is a label named *Find results*): the find field, the switches for case, whole words and regular expressions, *Prev* and *Next* (Enter and Shift+Enter, which wrap), the count ("3 of 12", "No results", "more than 10000", the pattern's error) and *Close* (Escape; the focus goes back to the page). There is **no replace row**: a page cannot be edited, so `app.search-and-replace-in-current-file` stays unavailable in reading mode (it is available in the editor as before), and the bar opened on a page shows only the find row. The bar follows the active tab: it works on the editor or the reading view that is on screen in the active pane, and a tab that shows neither leaves it with no target.
- *What is searched* is the text of the page **as drawn**, in reading order: the words of every block as laid out (a paragraph's rows are joined by the space they wrap at, so a phrase can match across the end of a row), a line break between blocks and between the rows of a code block or of a table, a space between the cells of a table row, and the properties' table when the page shows it. The marks of the source (`**`, `[[ ]]`, a link's address, the `[!note]` mark, the `$` of math) are not text and are not searched; a link's shown text is, and so are the placeholders `[image: alt]` and `[embedded: name]` that stand for a picture or embed that is drawn as text. **Not searched:** the text of a callout that is shut (it is not drawn), a picture, an equation or a diagram that is drawn as a picture of its own.
- *The matches* are the ones `ex_find_next` finds one after another in that text (at most 10,000 are kept and counted; a pattern that takes too long says so, as in the editor). **Every match is drawn behind its text in `colors.highlight`, the current one in `colors.selection`** (no new token); a match that spans several words is one band for each row.
- *The current match.* When the pattern or an option changes it is the first match at or below the top of the page, or the first of the page when there is none below; *Next* and *Prev* move it and wrap. The page scrolls **only when the current match is not fully on screen**, to put it a third of the way down. A change of the text of the note (another pane is editing it), of the width, of the font or of a closed callout lays the page out again and **keeps the current match**: when the text searched is the same, nothing changes; when it changed and there are **as many matches as before**, the current match keeps its number (so "3 of 12" stays "3 of 12" when another pane edits something else); when the number of matches changed, the first match that starts at or after where the current one was becomes current (none if there is none).
- *The cost.* The text and the matches are made when the page is laid out and only while a find is open (a page with no find open does no extra work); drawing the highlights costs the matches that are on screen. Nothing is written to the note or the session.

**Folds of an editor.** The folded headings and list items of an editor are part of the tab's state, saved with the cursor and the scroll position: the tab's `folds` key holds the **header line** of every folded region (the line that stays visible, from 0), in ascending order. The state is read **when the tab's state is captured** (the same moments as `cursor_line`: before the session is written, when the mode is toggled, and when the application closes) and **applied when the tab's editor is made** (at start, after a change of mode, and whenever the tab's content is made again, as when the tab moves to another window or the sidebar), before the cursor is placed: a number that names a line that is no longer the header of a region the editor can fold (the note changed outside, or fewer lines) is ignored, and a caret saved inside a region that is folded opens that region, as typing there always does. While folding is off in the settings (`fold_heading` and `fold_indent` both false) the key is **kept as it is**, neither applied nor cleared. Folds are kept by line number **and by the text of the header line** (`fold_keys`, ISSUES 120 e): a heading that moved because lines were added or removed above it outside Exhaust between two sessions is found by its text and folded again; a header whose text changed is folded by its line, as before. Nothing else is read from the note. Folding changes how the page is shown and never the text.

**Folds of callouts.** A callout in reading mode starts shut when its marker says `-` and open otherwise (`+` or none), as before (a shut callout hides all that is inside it, the title of a callout inside it too, since 2026-12-11: it showed before); clicking its title toggles it. What the reader toggled is now kept: in the view, so a rebuild of the page (the note was edited in another pane, a setting changed) keeps it, and in the tab, so that it survives switching to the editor and back and closing the application. A callout is told apart by its **key**: FNV-1a (64 bits) over the callout's type number (0 to 12, as `frame_callout`), a byte `0x1f`, the callout's title text as drawn, a byte `0x1f` and the number of callouts with the same type and title that come before it in the note (in decimal), written as 16 lower-case hexadecimal digits. A callout keeps its state when other callouts are added or removed; one whose title is edited goes back to its marker. Only callouts the reader toggled are remembered, and one that is put back to what its marker says is forgotten (so a marker the author changes later is believed). The `callouts` key lists them as `c<key>` (shut) and `o<key>` (open), at most 256, the newest last (the oldest is dropped past that). A word that is not `c` or `o` and 16 hexadecimal digits is ignored when read and not written back.

*Where the pieces are.* `ex_readingview_set_find` and its companions (`src/ui/reading_view.c`; the find bar's reading branch is in `src/ui/findbar.c`), `ex_editor_folded_lines` and `ex_editor_set_folded_lines` (`src/ui/editor.c`), `ex_reading_callout_state` and `ex_reading_set_callout_state` (the view's list of toggled callouts), `ExTab.folds` and `ExTab.callouts` with `ex_ws_set_tab_view_state` (`src/workspace/workspace.c`).

*Not built:* find across the closed callouts of a page (they would have to open), find in the text of a picture's alt, an equation or a diagram, replace in reading mode, a saved scroll position for reading mode is built (`reading_scroll`, ISSUES 120 i: where a page is scrolled to comes back after a restart, as far as the page can scroll when it is laid out; a page whose pictures or diagrams are still loading may open a little short), and find in the pages of the slides.

## Fonts (W7)

*Since 0.1.0.* Three settings of `[appearance]` name the **family** each part of the program is drawn in (typed on the Appearance page, or, *since 2026-12-11 (ISSUES 118 a)*, chosen from the list of installed families that the buttons *Choose the interface / text / monospace font from the list* open: each family of the font scan once, sorted, with a search box; for the monospace font the families that have a face whose letters are all one width come first), `font_size` is the size, and all four change what is on screen **at once**, whoever changed them (the Appearance page, the Theme page, Ctrl and the wheel, a theme file that is reloaded). Before W7 the program drew everything in the two built-in faces and read `font_size` only when it started.

**What each font draws.**

| Setting | Role | Draws |
| --- | --- | --- |
| `font_interface` | interface | menus, buttons, lists, the explorer, tabs and their titles, the panels, dialogs, the status bar, tooltips, the settings screens, and the labels of the graph, the canvas, bases, the PDF, picture and media views |
| `font_text` | text | the text of notes (source mode, live preview and reading mode), the inline title, the text fields, slides, the text of the cards of a canvas and the labels of Mermaid diagrams |
| `font_mono` | mono | code: code spans and fenced or indented code blocks in the editor and in reading mode (everything the tokenizer marks as code) |

Math (STIX Two Math), the icons and the PDF export are not affected: an export always uses the built-in fonts (a later slice, D1, gives it system fonts).

**Which name is used.** For each role: (1) the setting, if it is written in a settings file (the vault's or the global one: `ex_settings_is_written`) and is not empty; else (2) the theme's `fonts.<role>` token, if the theme in use sets one; else (3) the setting's default. A setting that is written therefore wins over a theme, as `accent_color` does (*Loading themes and snippets*); a theme that sets fonts changes only what the user has not chosen. High contrast does not use the theme file, so its tokens are not in force, and the settings still are.

**How a name finds a font.** The name is a family name, compared without regard to case. (1) The two built-in families, `Atkinson Hyperlegible` and `Atkinson Hyperlegible Mono`, are always there, for any role (a text font of `Atkinson Hyperlegible Mono` is allowed). (2) Any other name is looked up among the families of the system font database (the scan of the operating system's font folders that also supplies fallback fonts). (3) A name that matches nothing, or an empty value, is drawn in the built-in face of the role (`Atkinson Hyperlegible` for the interface and the text, `Atkinson Hyperlegible Mono` for code). The scan runs on a worker thread after the window opens, so a name that is not a built-in one is drawn in the built-in face until the scan has finished, and then the same lookup is made again and the text is drawn again with the font the user chose; nothing needs to be set twice. When the user sets a name on the Appearance page after the scan has finished and no installed family has it, the status bar says so (*The font "X" is not installed. The built-in font is used.*); the value is kept.

**Styles.** Regular, bold, italic and bold italic ask the family for the face with those flags; the best match is used. A family with no bold face draws bold text in its regular face: *Since 2026-12-09 (ISSUES 118 b):* where the family has no such face, Exhaust makes a **synthetic** one from the regular face: italic leans the glyphs by 0.2 of their height (a shear, with HarfBuzz told the same slant), bold thickens their outlines by 1/24 of the size and widens each advance by as much (a bitmap or colour face is drawn as it is). A character the chosen face lacks is drawn from another font of the system as before (fallback never shows an empty box where any installed font has the character).

**Size.** `font_size` is the size of text in points, for the whole program, 8 to 48 (a value outside it is brought into it), at 100 percent zoom; the size drawn is `font_size` times the display scale times the interface zoom (`zoom_percent`). A change lays out every editor, reading view, tab title, list and view again in the next frame (a drawn table or equation in live preview too). Row heights of text stay a percent of the size (`sizes.line_height`).

**Quick font size.** With `quick_font_size` on (the default), holding Ctrl (Cmd on a Mac) and turning the wheel over the text of a note (the editor in source mode or live preview, or the reading view) changes `font_size` by 1 for each notch of the wheel (up is larger; the small steps of a touchpad add up to a notch), within 8 to 48, and writes it at once. Elsewhere Ctrl and the wheel keep their meaning (zooming a picture, a PDF, the canvas or the graph). A pinch gesture is not built.

**Where the pieces are.** `ExFontLib` keeps a family for each role (`ex_fontlib_set_family`) and `ex_font_role` gives the font for a role and a style (the lookup is made once for each role and style and kept until a family or the font database changes; `ex_fontlib_generation` grows then, so every layout and cache that is keyed by it is made again); `ex_ui_set_base_size` and `ex_ui_fonts_changed` tell a window's widgets; `ex_font_family_choose` and `ex_font_size_clamp` and `ex_font_size_step` (`exhaust_shell.h`) hold the rules above as plain functions. Every window, the main one and the pop-outs, gets the change.

*Not built:* a list of the installed fonts to choose from (the Appearance page takes a family name typed in), a font for each of the headings, font features and ligature settings, a pinch gesture, system fonts in the PDF export (D1).

## Input methods (R3)

*Since 0.1.0.* Text input is switched on for every window, so an input method (IME) can compose in any text field. **The text being composed goes to the field that has the keyboard focus** in the window the event is for (`ex_ui_set_composition`), as the committed text does: the note's editor, the inline title, the find and replace fields, the quick switcher and search boxes, the text boxes of dialogs and of the settings. (Before R3 it always went to the note's editor, so composing in the title showed the pre-edit text in the note.) **The input method's window (the list of candidates) is placed at the caret of that field** (`SDL_SetTextInputArea`, after every event), in the window the last event was for, including a pop-out window. A commit is typed as it is (never paired, no list continued: *Typing helpers*, `smart_typing`); an empty composition does not clear one that is showing (some systems send it before the commit), a commit does. *Not built:* ending a composition when the focus moves to another field (it stays until a commit or an empty composition; ISSUES 122), and a pre-edit inside the title's own drawing is as plain as in the note. The hand pass on each system is `docs/HANDTEST-R1-R3.md`.

## Tooltips

*Since 0.1.0.* Every button that shows an icon (the ribbon, the tab strip of a sidebar, the explorer's toolbar, the pane's header, the graph's gear and wand, the list of open tabs; not an entry of a popup menu, which has its own label) shows its name as a **tooltip**: simple text in the middle of a grey box, **below the pointer**, after the pointer has rested on the button for 500 ms (`ex_ui_set_tooltip_delay`). The text is the button's accessible name; the box is as wide as its text and a margin, in the theme's `colors.tooltip_text` (white-grey) on `colors.tooltip_background` (grey), with the corner radius of the theme. It is centred on the pointer, kept 4 px inside the window, and goes above the pointer when there is no room below it. It is drawn last, over everything. A click, a key, the wheel, the pointer leaving the window or the button, and the button going away put it away; it stays away while the pointer stays on the button after a click. It follows the pointer onto another icon button only after the delay again. The delay is `[interface] tooltip_delay_ms` (default 500) and `[interface] show_tooltips = false` turns them off. **A button under the pointer is drawn lighter** (`colors.surface_hover`, the colour a pressed-then-released button had before) as the pointer moves over it, not only after a press (ISSUES 115). **The tab's close mark and the "+" of the tab strip** show their names ("Close <note>", "New tab") the same way, though they show text (`ExWidget.tooltip`, since 2026-12-07). **A text button whose text was cut** with an ellipsis (a tab's title in a narrow strip) shows its whole text the same way (`ExWidget.full`, `ex_widget_set_full`; since 2026-12-09, ISSUES 115 a); a text button that shows all of its text has none. **The status bar's message**, cut with an ellipsis when the window is narrow, shows its whole text the same way (a label with `full`; since 2026-12-09, ISSUES 115); a message that fits has none. **Not built:** tooltips for other buttons that show text, and an explanation for the status bar's items (*Saved*, the word count), which say all they have to say. **The keyboard (ISSUES 115 a, since 2026-12-06):** Tab or Shift+Tab onto such a button shows its name the same way, after the same delay, centred below the button; any other key puts it away.

## The writing area: look and feel

What the page you write on does, apart from the text itself. The explorer's buttons stay left-justified; none of this changes them.

- **Line height.** `sizes.line_height` (default `150`) is a percent of the *text size*, as a style sheet's `line-height` is: 150 at 16 px is 24 px a row, never less than the font's own line. (Before the look-and-feel pass it was a percent of the font's own line, which made a row 32 px and the text look double-spaced.)
- **Air above headings.** In live preview a heading of level 1, 2 or 3 takes a blank row above its text (a row of its own: keys and clicks pass over it, it has no line number), because the heading's letters are taller than one row and want air above them; levels 4 to 6 do not. Source mode and a pane that does not wrap are unchanged. **A wrapped heading 1 or 2 has a blank row above each of its later rows as well** (2026-11-30, ISSUES 89): the rows are whole and 24 px at 16 px text, and a heading 1's letters are 32 px and a heading 2's 25.6 px, so at a pitch of one row the rows collided or touched; at two rows the pitch is 1.5 and 1.9 times the letters (heading 3, at 21.9 px, keeps one row). The blank rows are passed over by the keys and belong to the row below for a click. A line whose tokens change without being edited (a fence opened above a heading, a heading closed by one) is measured again: its rows are what a fresh editor on the same text would give (`test_wrap`).
- **Room at the sides.** The text starts 28 px from the left edge of its column (a 14 px margin for the fold marker and 14 px of air) and wraps 24 px before the right edge, so a line never runs into the pane's edge.
- **Hanging rows.** The rows after the first of a wrapped list item or quote start under the item's text, not under its marker: in live preview and in source mode.
- **Quote bar.** A quote's bar is 3 px in the accent color (a callout's is its own color), in the editor and in reading mode.
- **Focus.** A focused editor or reading view shows a 2 px accent bar along its left edge, the whole height of the page (it also tells which pane is the active one); **while the note's title is being edited the page keeps the same bar and the title draws none of its own** (it used to draw a short bar along the title's edge, in the middle of the window); the caret is the rest of the focus mark. Every other widget keeps the 2 px focus ring. The caret stays solid while keys are pressed or the pointer is used and blinks again after half a second.
- **Pointer.** The pointer is the text pointer over an editor.
- **Scroll bar.** A thin thumb at the right edge of the editor and of the reading view (not of the narrower column) while the text is taller than the window. Drag the thumb, or press in the strip (the last 16 px) beside it to jump there. The strip is not text: a click there never moves the caret.
- **The wheel glides.** A turn of the wheel scrolls over a few frames (a third of what is left each frame) and ends exactly where the turn asked; typing, a key or a click ends the glide at once. The main loop draws without waiting for an event while a glide runs (`ex_ui_request_frame`).
- **Placeholder.** An empty note shows *Start writing…* in the faint text color in the first row (not in the title).
- **Properties** drawn in live preview are a table without a header row: a table whose header cells are all empty draws no header row (in every view that draws tables).

## Table editing

The 15 `table.*` commands (and `editor.insert-table`) of the Commands table work on the Markdown table the primary caret is in. Since: 0.1.0. They are *available* (not greyed in the palette or the slash menu) only where they apply, and each is one text edit, so one undo step.

- *What is a table.* A header row, then a delimiter row with the same number of cells (each cell dashes with an optional colon at either end), then the rows after it, up to a blank line, a line without an unescaped `|`, or a line that starts another block (a quote `>`, a code fence, a heading). The outer pipes are optional; `\|` is a pipe inside a cell. A table inside a fenced code block is not edited. *Since 2026-12-09 (ISSUES 45):* a table in a block quote (`> | a | b |`, also `> > ` nested) or indented under a list item is edited: each line's prefix (blanks, then each `>` and the blanks after it) is kept as it is and the cells are read after it; a table ends at a line with another quote depth.
- *Where the caret is.* The column is the cell the caret is in (a caret on a pipe belongs to the cell on its left); the row is the line. The header and the delimiter row are not body rows.
- *Availability.* All commands need a caret in a table. `table.add-row-above`, `table.delete-row` and `table.duplicate-row` need a body row; `table.move-row-up` a body row that is not the first, `table.move-row-down` one that is not the last; `table.add-row-below` works from any row (from the header or the delimiter row it adds the first body row); `table.move-column-left` and `-right` need a column on that side; `table.delete-column` needs more than one column; the `table.align-*` commands need a delimiter cell in the caret's column.
- *What changes.* Only the table's lines. The column commands (add, delete, duplicate, move) write the whole table again with every column as wide as its widest cell (at least 3), the outer pipes added, and cells aligned by their column's alignment; a cell's text is copied unchanged. The row commands add, copy, swap or remove whole lines; a new row is written with the column widths, a copied or swapped row keeps its text exactly, and the other lines are not touched. The align commands change only the caret's delimiter cell (`:---`, `:-:`, `---:`; its width is kept, at least 3), and do nothing (no undo step) when it already has that alignment. A row with more cells than the header keeps them: the table is given that many columns, so no cell's text is lost. Line breaks (CRLF or LF) and the text before and after the table are kept. A width is the number of **columns** the text takes in a monospace display (ISSUES 45): two for each East Asian wide or fullwidth character and each emoji, none for a combining mark, a joiner or a variation selector, one for the rest; a table with Chinese, Japanese, Korean or emoji text lines up in other editors that count the same way.
- *The caret* goes to the start of the cell the command is about (the new, copied or moved cell or row; the same column of the next row after a delete).

## Slash commands

The slash menu opens when you type `/` at the start of a line or after a blank space. It lists every command registered with the `editor` flag, in command palette order, matched with the same fuzzy matching as the command palette (`scf` finds *Save current file*). `Esc` or `Space` closes it. The list itself is therefore the set of editor commands in the command registry; it is not a separate list.

The Obsidian Help pages do not list the default slash commands, so Exhaust defines its own list: the commands in the Commands table marked *Editor: yes*. They are, in table order:

- `editor.add-cursor-above`: Add cursor above
- `editor.add-cursor-below`: Add cursor below
- `editor.add-embed`: Add embed
- `editor.add-internal-link`: Add internal link
- `editor.add-tag`: Add tag
- `bases.insert-new-base`: Bases: Insert new base
- `editor.clear-formatting`: Clear formatting
- `editor.cycle-bullet-checkbox`: Cycle bullet/checkbox
- `editor.delete-paragraph`: Delete paragraph
- `editor.fold-all-headings-and-lists`: Fold all headings and lists
- `editor.fold-less`: Fold less
- `editor.fold-more`: Fold more
- `editor.indent-list-item`: Indent list item
- `editor.insert-attachment`: Insert attachment
- `editor.insert-callout`: Insert callout
- `editor.insert-code-block`: Insert code block
- `editor.insert-footnote`: Insert footnote
- `editor.insert-horizontal-rule`: Insert horizontal rule
- `editor.insert-markdown-link`: Insert Markdown link
- `editor.insert-math-block`: Insert math block
- `editor.insert-table`: Insert table
- `editor.move-line-down`: Move line down
- `editor.move-line-up`: Move line up
- `note-composer.extract-current-selection`: Note composer: Extract current selection...
- `note-composer.extract-this-heading`: Note composer: Extract this heading...
- `editor.remove-heading`: Remove heading
- `editor.rename-this-heading`: Rename this heading...
- `editor.set-as-heading-1`: Set as heading 1
- `editor.set-as-heading-2`: Set as heading 2
- `editor.set-as-heading-3`: Set as heading 3
- `editor.set-as-heading-4`: Set as heading 4
- `editor.set-as-heading-5`: Set as heading 5
- `editor.set-as-heading-6`: Set as heading 6
- `editor.spelling-add-word-to-dictionary`: Spelling: Add word to dictionary
- `editor.spelling-replace-with-suggestion`: Spelling: Replace with the next suggestion
- `table.add-column-to-the-left`: Table: Add column to the left
- `table.add-column-to-the-right`: Table: Add column to the right
- `table.add-row-above`: Table: Add row above
- `table.add-row-below`: Table: Add row below
- `table.align-center`: Table: Align center
- `table.align-left`: Table: Align left
- `table.align-right`: Table: Align right
- `table.delete-column`: Table: Delete column
- `table.delete-row`: Table: Delete row
- `table.duplicate-column`: Table: Duplicate column
- `table.duplicate-row`: Table: Duplicate row
- `table.move-column-left`: Table: Move column left
- `table.move-column-right`: Table: Move column right
- `table.move-row-down`: Table: Move row down
- `table.move-row-up`: Table: Move row up
- `templates.insert-current-date`: Templates: Insert current date
- `templates.insert-current-time`: Templates: Insert current time
- `templates.insert-template`: Templates: Insert template
- `editor.toggle-blockquote`: Toggle blockquote
- `editor.toggle-blue-highlight`: Toggle blue highlight
- `editor.toggle-bold`: Toggle bold
- `editor.toggle-bullet-list`: Toggle bullet list
- `editor.toggle-checkbox-status`: Toggle checkbox status
- `editor.toggle-code`: Toggle code
- `editor.toggle-comment`: Toggle comment
- `editor.toggle-fold-on-the-current-line`: Toggle fold on the current line
- `editor.toggle-green-highlight`: Toggle green highlight
- `editor.toggle-heading`: Toggle heading
- `editor.toggle-highlight`: Toggle highlight
- `editor.toggle-inline-math`: Toggle inline math
- `editor.toggle-italic`: Toggle italic
- `editor.toggle-numbered-list`: Toggle numbered list
- `editor.toggle-orange-highlight`: Toggle orange highlight
- `editor.toggle-purple-highlight`: Toggle purple highlight
- `editor.toggle-red-highlight`: Toggle red highlight
- `editor.toggle-strikethrough`: Toggle strikethrough
- `editor.toggle-yellow-highlight`: Toggle yellow highlight
- `editor.unfold-all-headings-and-lists`: Unfold all headings and lists
- `editor.unindent-list-item`: Unindent list item
- `unique-note-creator.add-unique-internal-link`: Unique note creator: Add unique internal link

75 commands.


## Default editing shortcuts

Copied as facts (key combinations) from the Obsidian Help page "Editing shortcuts". Exhaust's text editing must support these defaults. Customizable command shortcuts are in `hotkeys.ini`.

### Windows and Linux shortcuts

#### Common actions

| Action | Shortcut |
|-|-|
| Copy | `Ctrl+C` |
| Cut | `Ctrl+X` |
| Paste | `Ctrl+V` |
| Paste without formatting | `Ctrl+Shift+V` |
| Undo | `Ctrl+Z` |
| Redo | `Ctrl+Shift+Z` or `Ctrl+Y` |
| Copy paragraph | `Ctrl+C` (with no selected text) |
| Cut paragraph | `Ctrl+X` (with no selected text) |

#### Text editing

| Action | Shortcut |
|-|-|
| Insert new line| `Enter` |
| Delete the previous character | `Backspace` |
| Delete the next character | `Delete` |
| Delete the previous word | `Ctrl+Backspace` |
| Delete the next word | `Ctrl+Delete` |
| Delete the current line | `Ctrl+Shift+K` (with no selected text) |

#### Text navigation

| Action | Shortcut |
|-|-|
| Move the cursor one character | `Left/→` |
| Move the cursor to the beginning of the previous word | `Ctrl+←` |
| Move the cursor to the end of the next word | `Ctrl+→` |
| Move the cursor to the beginning of the current line | `Home` |
| Move the cursor to the end of the current line | `End` |
| Move the cursor to the previous line | `↑` |
| Move the cursor to the next line | `↓` |
| Move the cursor to the beginning of the note | `Ctrl+Home` |
| Move the cursor to the end of the note | `Ctrl+End` |
| Move the cursor up one page | `Page up` |
| Move the cursor down one page | `Page down` |

#### Text selection

| Action | Shortcut |
|-|-|
| Simplify selection | `Escape` |
| Select all | `Ctrl+A` |
| Extend selection one character | `Shift+Left/→` |
| Extend selection to the beginning of the previous word | `Ctrl+Shift+←` |
| Extend selection to the end of the next word | `Ctrl+Shift+→` |
| Extend selection to the beginning of the current line | `Shift+Home` |
| Extend selection to the end of the current line | `Shift+End` |
| Extend selection to the beginning of the note | `Ctrl+Shift+Home` |
| Extend selection to the end of the note | `Ctrl+Shift+End` |
| Extend selection one page up | `Shift+Page up` |
| Extend selection one page down | `Shift+Page down` |

### macOS shortcuts

#### Common actions

| Action | Shortcut |
|-|-|
| Copy | `Cmd+C` |
| Cut | `Cmd+X` |
| Paste | `Cmd+V` |
| Paste without formatting | `Cmd+Shift+V` |
| Undo | `Cmd+Z` |
| Redo | `Cmd+Shift+Z` |
| Copy paragraph | `Cmd+C` (with no selected text) |
| Cut paragraph | `Cmd+X` (with no selected text) |

#### Text formatting

| Action | Shortcut |
| ---- | ---- |
| Bold text | `Cmd+B` |
| Italic text | `Cmd+I` |

#### Text editing

| Action | Shortcut |
|-|-|
| Insert new line| `Enter` |
| Delete the previous character | `Backspace` |
| Delete the next character | `Delete` |
| Delete the previous word | `Option+Backspace` |
| Delete the next word | `Option+Delete` |
| Delete to the beginning of the current line | `Cmd+Backspace` |
| Delete to the end of the current line | `Cmd+Delete` |
| Delete the current line | `Cmd+Shift+K` (with no selected text) |

#### Text navigation

| Action | Shortcut |
|-|-|
| Move the cursor one character | `Left/→` |
| Move the cursor to the beginning of the previous word | `Option+←` |
| Move the cursor to the end of the next word | `Option+→` |
| Move the cursor to the beginning of the current line | `Cmd+←` |
| Move the cursor to the end of the current line | `Cmd+→` |
| Move the cursor to the previous line | `↑` |
| Move the cursor to the next line | `↓` |
| Move the cursor to the beginning of the note | `Cmd+↑` |
| Move the cursor to the end of the note | `Cmd+↓` |
| Move the cursor up one page | `Fn+↑` |
| Move the cursor down one page | `Fn+↓` |

#### Text selection

| Action                                                 | Shortcut                   |
| ------------------------------------------------------ | -------------------------- |
| Simplify selection                                     | `Escape`                   |
| Select all                                             | `Cmd+A`                    |
| Extend selection one character                         | `Shift+Left/→`   |
| Extend selection to the beginning of the previous word | `Option+Shift+←`  |
| Extend selection to the end of the next word           | `Option+Shift+→` |
| Extend selection to the beginning of the current line  | `Cmd+Shift+←`              |
| Extend selection to the end of the current line        | `Cmd+Shift+→`    |
| Extend selection to the beginning of the note          | `Cmd+Shift+↑`       |
| Extend selection to the end of the note                | `Cmd+Shift+↓`     |
| Extend selection one page up                           | `Ctrl+Shift+↑`      |
| Extend selection one page down                         | `Ctrl+Shift+↓`    |

## Markdown tokens and the HTML subset

*Since 0.1.0 (sub-slice 3a).* The tokenizer (`include/exhaust_markdown.h`) gives every construct of a note a *span*: a kind, a byte range in the note's text, a level or flags and the span it sits inside. It never changes the text. The kinds are named here because the editor, reading mode, the index, Lua and style snippets refer to them.

**Block kinds:** `frontmatter` (a `---` block on the first line, ended by `---` or `...`), `heading` (level 1 to 6; ATX `#` and setext underlines), `paragraph`, `blockquote`, `callout`, `list` and `list_item` (level 1 for a bullet, 2 for an ordered item), `task` (the `[ ]` of a task: flags 0 open, 1 done, 2 any other character), `code_block` (flags 0 fenced, 1 indented; `code_info` is the text after the opening fence, `code_body` the code), `math_block` (`$$ ... $$`), `table`, `table_row` (flags 1 header, 2 delimiter row), `table_cell` (level is the column, flags the alignment: 0 none, 1 left, 2 center, 3 right), `hr`, `footnote_def`, `comment_block` (`%% ... %%` over several lines) and `html_block`.

**Inline kinds:** `emphasis` (`*a*`, `_a_`), `strong` (`**a**`), `strike` (`~~a~~`), `highlight` (`==a==`), `code_span`, `math_inline` (`$a$`, `$$a$$`), `link` and `image` (with `link_text` and `link_dest` and `link_title`), `wikilink` and `embed` (`![[...]]`; with `link_target`, `link_heading`, `link_block` and `link_alias`), `autolink`, `footnote_ref` (`[^id]`), `inline_footnote` (`^[text]`), `tag` (`#tag`, `#nested/tag`), `block_id` (`^id` at the end of a line), `comment_inline` (`%%text%%`), `html_inline`, `escape` (`\*`) and `hard_break`. Every construct also has `marker` spans for its syntax characters (the `#` of a heading, the `**` of strong text, the brackets of a link): live preview hides markers away from the cursor.

**Rules that decide the shape.** A tag starts after the start of a line, a space or an opening bracket, may contain letters, digits, `_`, `-` and `/`, and must contain a character that is not a digit. A block ID is `^` followed by letters, digits and `-`, after a space or at the start of a line, at the end of the line. Inline math opens with a `$` that is not followed by a space and closes with a `$` that is not preceded by a space and not followed by a digit. A list item may start a list only when it is not empty or, for an ordered list interrupting a paragraph, starts at 1. A table needs a delimiter row with as many columns as the header. Links and wikilinks do not cross a blank line; a wikilink does not cross a line break. "Code" is a `code_span` or a `code_block` only: an HTML `<code>` tag is an `html_inline` span, so a link or a tag written between `<code>` and `</code>` is still found (found by `hunt_extract`, ISSUES 97).

**Callouts.** A block quote whose first line is `[!type]`, optionally followed by `+` (open) or `-` (closed) and a title, is a callout. The type is not case-sensitive. The canonical types are `note`, `abstract` (aliases `summary`, `tldr`), `info`, `todo`, `tip` (`hint`, `important`), `success` (`check`, `done`), `question` (`help`, `faq`), `warning` (`caution`, `attention`), `failure` (`fail`, `missing`), `danger` (`error`), `bug`, `example` and `quote` (`cite`). The callout span's level is the canonical type (an unknown type is `note`) and its flags are the fold state (0 none, 1 open, 2 closed); `callout_type` and `callout_title` spans hold the text, so a custom callout defined by a style snippet can be matched by its own name. Callouts nest.

**HTML subset (`include/exhaust_html.h`).** HTML in a note is parsed by Exhaust itself, never rendered by a browser, and only this subset is kept:
- *Tags:* `a`, `abbr`, `b`, `blockquote`, `br`, `caption`, `code`, `del`, `details`, `div`, `em`, `h1` to `h6`, `hr`, `i`, `img`, `ins`, `kbd`, `li`, `mark`, `ol`, `p`, `pre`, `q`, `s`, `samp`, `small`, `span`, `strong`, `sub`, `summary`, `sup`, `table`, `tbody`, `td`, `tfoot`, `th`, `thead`, `tr`, `u`, `ul`, `var`.
- *Attributes:* `href` and `src` (only `http`, `https`, `mailto`, a relative path or a `#` fragment; never `javascript:` or `data:`), `alt`, `title`, `width` and `height` (whole numbers), `colspan` and `rowspan` (whole numbers), `align` (`left`, `center`, `right`), `open` (on `details`) and `id`. Every other attribute, including `style`, `class` and the `on...` handlers, is dropped.
- *Everything else* (`iframe`, `object`, `embed`, `form`, `font`, unknown tags and so on) loses its tags and keeps its text; `script` and `style` lose their content as well. Comments are dropped. Character references (`&amp;`, `&lt;`, `&#65;`, `&#x41;` and the common named ones) are decoded. Nesting deeper than 64 levels is flattened. A tag that is not closed is closed at the end of its parent. Cleaning is stable: cleaning the cleaned text changes nothing.

**Live preview and source mode (sub-slice 3b).** The editor has three display modes: *plain* (one font; used for fields and diffs), *source* (the Markdown unchanged, its syntax in a quieter color, headings, code and links styled) and *live preview*. A tab's `mode` in the session file is `live`, `source` or `reading` (sub-slice 3c), the setting `[editor] default_mode` (`live_preview` or `source`) decides the editing mode of new tabs and `[editor] default_view` (`editing` or `reading`) whether a new tab opens editing or reading. In live preview the `marker` spans of a construct are hidden unless a cursor or selection touches the construct (its closed range, so the edge counts); for block quotes, callouts and list items the line the cursor is on is what counts. Stand-ins are drawn in place of syntax: a bullet for `-`, `*` and `+` (ordered numbers stay), a box for `[ ]` and `[x]`, a bar for each `>`, ` > ` for the `#` of `[[Page#Heading]]`; `[[Page|alias]]` shows the alias, `[text](url)` shows the text, a callout with a title shows the title instead of `[!type]`, and a fence shows only its language. Math, embeds, images, tables, comments, HTML and front matter stay as source until their renderers exist. The text is never changed by the mode. **Since 2026-12-10 (the owner: live preview shows the note rendered, with none of its formatting text):** while no caret or selection touches them, `%%comments%%` (inline and over several lines) and `<!-- comments -->` (inline, and an HTML block that is a comment) are not shown; an inline HTML tag is not shown and the text of its element takes its style when the closing tag is on the same line (`<b>` and `<strong>` bold, `<i>`, `<em>` and `<cite>` italic, `<u>` and `<ins>` underlined, `<s>`, `<del>` and `<strike>` struck, `<mark>` highlighted, `<code>`, `<kbd>` and `<samp>` as code, `<sub>`, `<sup>` and `<small>` small; any other tag only goes, and so does `<br>`); a caret anywhere in the element shows the source. An inline equation (`$...$`, and `$$...$$` inside a line) is drawn with the math renderer on the line's baseline in the text's color (an equation that cannot be laid out shows its source in the error color); a caret in it shows its source. Its layout is kept with the line's layout (`LRUN_MATH`, `src/ui/editor_layout.c`). Still source inside a paragraph: a picture or an embed (`![[a.png]]` next to other text; on a line of its own it is drawn, see *Rendered blocks in live preview*), and an HTML element whose closing tag is on another line. A tall inline equation can overlap the line above or below, as in reading mode (ISSUES 66).

**Reading mode and folding (sub-slice 3c).** Reading mode shows the note as formatted pages and cannot edit; it is the `reading` tab mode, switched by the command `app.toggle-reading-view` (`Ctrl+E`) and back to the editing mode the tab had before (the setting's default if it had none). It is built from the same text with md4c plus Exhaust's own handling of wikilinks, embeds, tags, highlights, comments, callouts, footnotes and math; the text in a reading view is the note as plain text for a screen reader. Clicking an external link (`http`, `https`, `mailto`) opens the system's handler (never an embedded browser); an internal link opens the note when its name matches (full link resolution is sub-slice 4a); a callout marked `+` or `-` can be folded by clicking its title (a view state that is not saved). Folding (editor, source mode and live preview): a heading folds the lines up to the next heading of the same or a higher level (only headings at the top of the note), a list item folds its continuation lines and nested items; `[editor] fold_heading` and `fold_indent` switch the two kinds, and turning a kind off shows its folded regions again. A triangle in the left margin of a header line folds or opens it (open ones show on the caret's line and, since 2026-12-11 (ISSUES 89), on the line under the pointer in the focused note; folded ones always, with `...` after the header). Commands: `editor.fold-all-headings-and-lists`, `editor.unfold-all-headings-and-lists`, `editor.toggle-fold-on-the-current-line` (the header on the line, or else the innermost region around it), `editor.fold-more` (folds the deepest level of regions that are shown and still open) and `editor.fold-less` (opens the shallowest level of folded regions). Folds are a view and never change the text: a caret that moves into hidden text opens the fold (Up, Down, Left and Right skip hidden lines), folded regions follow the edits made above them, and a region that no longer exists (its header was deleted or changed) is shown again. They are not saved in the session file (a later minor version may add that as a new key).

**Editing (sub-slice 3d).** *Keys.* The editor reads key presses through one function, `ex_edit_action_for(key, modifiers, mac)`, which maps every default shortcut of "Default editing shortcuts" below to an action; a test reads the tables of this file, so a row added there needs an expectation in the test. On macOS Cmd is the primary modifier and Option moves by words, Cmd+Left and Cmd+Right go to the ends of the line, Cmd+Up and Cmd+Down to the ends of the note, Cmd+Backspace and Cmd+Delete delete to the start and end of the line, and Ctrl+Shift+Up and Ctrl+Shift+Down extend the selection by a page; Page Up and Page Down are the Fn+arrow keys. Letter shortcuts follow the key's label on Latin layouts (QWERTZ, AZERTY, Dvorak) and the key's position on a US keyboard on layouts with other letters (Cyrillic, Greek, Hebrew, Arabic). Copy and cut with nothing selected act on the whole line (a paragraph is a line of the note); *Delete the current line* (Ctrl+Shift+K or Cmd+Shift+K) works with nothing selected. *Rectangular selection.* Dragging with Alt and Shift held makes one selection on every line between the line where the drag started and the line it is on, each covering the same horizontal span; a line that is shorter gets a caret (or a shorter selection) at its end; a drag that does not move sideways makes a column of carets. *Find and replace.* `app.search-current-file` (`Ctrl+F`) and `app.search-and-replace-in-current-file` (`Ctrl+H`) open the find bar for the note being edited, with the selected text (one line) as the pattern. Options: match case (off by default, Unicode simple case folding, no accent folding), whole word (a match must not touch a letter, digit or underscore), regular expression (PCRE2 syntax, UTF-8 and Unicode properties, `^` and `$` match at every line, a line break is `\n`, `\r\n` or `\r`). In plain mode the pattern is literal. In a replacement of a regular expression `$0` to `$9` and `${n}` are groups, `$$` is a dollar sign and `\n`, `\t`, `\r`, `\\` and `\$` are escapes; in plain mode the replacement is literal. A pattern that needs more than two million match steps stops with a message instead of hanging. Replace all is one undo step and leaves matches whose replacement is the same text alone. *Text formatting commands* (all are one undo step and act on every cursor): the inline toggles (`bold` `**`, `italic` `*`, `strikethrough` `~~`, `highlight` `==`, `code` `` ` ``, `inline math` `$`, `comment` `%%`) wrap the selection or put a pair of markers around the caret, and take them off if they are already there (also when the selection includes them); `toggle-heading` cycles none, 1 to 6 and none, `set-as-heading-N` sets level N (again on level N removes it) and `remove-heading` removes it; the list, quote and checkbox commands act on every line the selections touch (blank lines are skipped by the list commands): *Toggle bullet list* and *Toggle numbered list* switch off when every line already has it, *Toggle checkbox status* flips `[ ]` and `[x]` and makes plain text and bullets into open tasks, *Cycle bullet/checkbox* goes plain, bullet, task, plain; *Indent list item* and *Unindent list item* use `[editor] indent_with_tabs` and `indent_width` and only act on list items; *Move line up/down* moves the lines the selections touch as one block; *Delete paragraph* deletes the run of non-blank lines around the caret and the blank line after it; the insert commands add a horizontal rule, a fenced code block, a callout (the lines become its text), a `$$` math block, a three-cell table, a footnote (`[^n]` at the caret and its definition at the end of the note), a Markdown link, an internal link, an embed or a tag, around the selection where that makes sense; *Clear formatting* removes the markers of bold, italic, strikethrough, highlight, code and comments and the heading, quote and list marker of the lines. Commands for features that are not built yet (tables, templates, the note composer, bases, colored highlights, unique notes, properties) stay unbound, so the slash menu lists them disabled. *Slash menu.* `[features] slash_commands` (off by default) turns it on; it opens when `/` is typed at the start of a line or after a space or tab, lists the commands marked *Editor: yes* in table order, narrowed by fuzzy matching of the text after the slash against the command name (all the letters in order; word starts, runs of letters and the start of the name rank higher), closes with Escape, a space, a line break, the caret leaving the typed text or a click elsewhere, and runs the selected command with Enter, Tab or a click after removing the `/` and the typed text.

**Spell check and word count (sub-slice 3e).** *Spell check* is `[editor] spellcheck` (on by default; the command `app.toggle-spellcheck` flips it) and `[editor] spellcheck_languages` (0.1.0 knows `en_US` only). The checker is Exhaust's own and reads Hunspell dictionaries (`.aff` and `.dic`): `SET UTF-8`, `FLAG` in its default form (one character), `PFX` and `SFX` (strip, add, a condition of characters, `.`, `[...]` and `[^...]`, the cross-product switch), `REP` (with `^` and `$` anchors and `_` for a space), `KEY`, `TRY`, `ICONV`, `NOSUGGEST` and `ONLYINCOMPOUND`; everything else, compounding included, is ignored, and a dictionary with another `FLAG` form or character set is refused with a message. A word is right when it is a stem, or a stem with a suffix, a prefix or both (both only when the groups allow crossing); a stem in lower case also accepts a capital first letter and all capitals, a stem with a capital accepts capitals; words with digits, single letters and runs over 60 bytes are never flagged. English (US) is built in (`third_party/dictionaries/en_US`, SCOWL, a permissive license). Unknown words get a wavy line in the error color in source mode and live preview, except in code, math, front matter, HTML, comments, tags, the address and target of links, embeds and the word the caret is in. Suggestions are tried in this order: a `REP` pair, two letters swapped, a neighbouring key from `KEY` (a qwerty keyboard when the file has none), a letter too many, a wrong letter (from `TRY`), a letter missing, and a space that makes two words. *Spelling: Replace with the next suggestion* (`editor.spelling-replace-with-suggestion`) replaces the word at the caret with the first suggestion and, run again, with the next ones, and the status line lists them; The context menu (W3) lists the suggestions of the word under the pointer, with *Add to dictionary* and *Ignore* (see *The context menu (W3)*). *Spelling: Add word to dictionary* (`editor.spelling-add-word-to-dictionary`) adds it to the vault's own list, `<vault>/.exhaust/dictionaries/custom.txt` (UTF-8, one word on each line, created when the first word is added, read at start; a word is accepted as written and in lower case). *Word count* is the feature `word_count` (on by default) and shows `N words, M characters` at the right of the status line for the note being edited, and `X of N words, M characters` with a selection. A word is a run of letters, digits and combining marks, with apostrophes (`'` and `’`) and hyphens inside it (`don't`, `well-known`), and each Han, Hiragana and Katakana character is a word of its own; underscores and other punctuation separate words. Front matter, comments, the syntax characters of Markdown (the `**` of bold text, the `#` of a heading, the brackets and bar of a link), a link's address, a code fence's language, images, embeds and HTML tags are not counted; link text, wikilink targets and aliases, tags and code are. Characters are Unicode characters of the same text without line breaks.

## Font cache

*Since 0.1.0. A cache, not user data: it may be deleted at any time and is rebuilt by scanning the OS font folders.* `fonts.cache` in the OS cache folder (`<cache>/Exhaust/`, see the cache folder table of the platform layer: `$XDG_CACHE_HOME` or `~/.cache` on Linux, `%LOCALAPPDATA%\Exhaust\Cache` on Windows, `~/Library/Caches` on macOS). It is not stored in the vault.

Plain text, written atomically. Line 1 is `EXHAUST-FONTS 1` (the format version; a different version is ignored and rescanned). Line 2 is `sig <16 hex digits>`: a hash of the path and modification time of every folder visited under the OS font folders. If the signature of a new walk differs, the cache is ignored. Then one line per font face, with fields separated by tabs: file path, face index, flags (1 bold, 2 italic, 4 monospaced, 8 color), family name, style name, and the coverage as 384 hexadecimal digits (192 bytes: one bit for each page of 128 code points below U+30000; a set bit means the face has at least one glyph in that page). Files with tabs or line breaks in a path or family name are left out.

## vaults.ini

*Since 0.1.0.* The list of vaults Exhaust remembers. One file for the user, in the OS config folder, not in any vault: `<config>/Exhaust/vaults.ini` with `<config>` = `$XDG_CONFIG_HOME` or `~/.config` on Linux, `%APPDATA%` on Windows, `~/Library/Application Support` on macOS. Plain text, INI style, written atomically. Removing a vault from the list never touches its files. A `path` or `name` is written with `%`, `#`, control characters (a line break among them) and a space at either end as `%XX`, and read back the same way, so a vault in a folder called `Notes #1` or with a name that has two lines stays one vault; a `%` that is not part of a valid `%XX` is read as it is.

```
[vaults]
last = 3f2a...          # id of the vault opened last (empty: none)

[vault.3f2a...]
path = /home/me/Notes   # canonical absolute path (symbolic links resolved), UTF-8
name = Notes            # the name shown in the vault list; defaults to the folder's name
opened = 1731400000     # when it was last opened, seconds since the Unix epoch
```

The section name carries the vault id: the first 32 hexadecimal digits of the SHA-256 of the canonical absolute path (see "Journal and session state"). When a vault is moved on disk and re-added, it gets a new id and a new section. Unknown keys and sections are kept and written back unchanged.

## Index

*Since 0.1.0 (sub-slice 4a-i).* The index is a SQLite database (`include/exhaust_index.h`) at `<cache>/vaults/<vault-id>/index.db`, where `<cache>` is the OS cache folder of "Where they live" below and `<vault-id>` the vault's id. It is never inside the vault. It is a cache: Settings has a *Rebuild vault cache* button that empties it and reads every note again, and a file that cannot be opened, is damaged or has a newer `user_version` than the program knows is deleted and made again. The database is in WAL mode: one writer connection (the indexer thread) and one read-only connection for each other thread that needs it.

**Schema.** `PRAGMA user_version` holds the schema version. A migration only adds tables, indexes and nullable or defaulted columns; no column is renamed, dropped or retyped. A migration that adds something filled from the notes also sets `files.indexed` to 0, so the next sync reads every note again. Notes are read as editing text: without the byte-order mark and, for files with CRLF throughout, with LF, so every offset in the index is an offset into what the editor holds.

| Version | Tables added |
| --- | --- |
| 1 (0.1.0, 4a-i) | `files`, `fts`, `lines`, `sections`, `blocks`, `tasks` |
| 2 (0.1.0, 4a-ii) | `names`, `links` |
| 3 (0.1.0, 4a-iii) | `tags`, `props` |
| 4 (0.1.0, 4d) | column `files.ctime` (creation time, default 0), for sorting by created |

- `files(id, path, kind, size, mtime, hash, indexed)`: every file of the vault that is not hidden (no name starting with a dot) and not excluded. `path` is relative to the vault with `/` separators; `kind` is the `ExFileKind` of the file name (1 Markdown note); `size` and `mtime` (nanoseconds) are what the sync compares; `hash` is the first 16 bytes of the SHA-256 of a note's text (NULL for other files and for a note that is not valid UTF-8); `indexed` is 0 until the note has been read.
- `fts`: an FTS5 table with the `trigram` tokenizer and `detail=none`, contentless; its rowid is `files.id` and its one column the text of the note. It serves only to find the notes that can hold a text: the search takes the three-character pieces of the query and asks for the notes that contain all of them, then checks those notes themselves (so a phrase, a regular expression or `line:` is always decided on the real text). A query under three characters scans every note.
- `lines(file_id, count, offsets)`: for each note, the number of lines and the start of every line as a list of variable-length integers (the difference to the line before).
- `sections(file_id, ord, level, title, start, end_, section_end, line)`: the headings of a note; `section_end` is where the next heading of the same or a higher level starts (or the end of the note).
- `blocks(file_id, block_id, start, end_, line)`: the paragraph, list item or quote that ends in a `^block-id`.
- `tasks(file_id, start, end_, line, state, text)`: a task line (`- [ ]`); state 0 open, 1 done, 2 any other character.

- `names(file_id, kind, key, text)`: what a link can call a file. Kind 0 is the file name (a note without `.md`, any other file with its extension), kind 1 the path from the vault (the same rule), kind 2 an alias (the `aliases` property of a note, a list or a text separated by commas). `key` is the name key; `text` the name as written.
- `links(file_id, ord, kind, target, target_key, name_key, heading, block, alias, start, end_, line)`: every link of a note in the order of the note: wikilinks (kind 0), embeds (1), Markdown links (2), Markdown images (3) and wikilinks inside properties (4). `target` is as written (decoded for Markdown links, `./` removed), without `#heading`, `#^block` and alias; it is empty for a link inside the same note. Web links and other links with a scheme are not stored. `name_key` is the key of the last part of `target` without `.md`: backlinks look for the links whose `name_key` is one of a note's names and then resolve each one.
- `tags(file_id, ord, start, tag, tag_key, line, in_props)`: a tag in the text (`#tag`) or in the `tags` property; `tag` without the `#`, `tag_key` its name key.
- `props(file_id, ord, name, name_key, type, value, start, end_, line)`: the properties of the frontmatter, in order; `type` is 0 text, 1 list, 2 number, 3 checkbox, 4 date, 5 datetime, 6 links; `value` is the text of a scalar or the items of a list joined by a line break; `start` and `end_` are the bytes of the lines the property occupies. A frontmatter that is not valid YAML (or that uses a flow mapping at the top, a key that is not at the start of a line, or a key twice) has no properties.

**Links resolve** by name key. `[[Note]]` finds the file whose name key is that of `Note` (a file name without `.md`, or with the extension for other files), then a note with that alias; `[[Folder/Note]]` finds a path that equals or ends with it; if several fit, the one in the folder of the note that holds the link wins, then the shorter path, then the path that sorts first. A Markdown link `[t](a/b.md)` is first tried as a path from its own note's folder (also `../`), then from the vault. *Since 2026-12-09 (ISSUES 119 c):* a wikilink written by hand that starts with `../` or `./` (`[[../Other/Note]]`) is read from its note's folder, the whole path, blind to case as names are; one that goes above the vault or names no file is not found. (Exhaust still never writes one.)

The trigram tables (`fts_*`) are at most 4 times the size of the notes' text (`ctest -R index_size` prints the ratio, 0.56 on the generated performance vault). Names are compared by a *name key*: Unicode NFC, then full case folding, then NFC again (`ex_name_key`).

## Properties

*Since 0.1.0 (sub-slice 4a-iii).* The frontmatter of a note (the first lines, between two lines of `---`) is YAML, read with libyaml. A property is a key at the start of a line; its value is a scalar, a list or something else (a nested mapping reads as text). Types: **text**, **list** (a YAML sequence), **number** (a plain integer or decimal), **checkbox** (plain `true` or `false`), **date** (`YYYY-MM-DD`), **datetime** (`YYYY-MM-DDTHH:MM`, seconds and a zone are allowed, a space may replace the `T`) and **links** (a value that holds `[[...]]`). Quoted values are text (or links). `tags`, `aliases` and `cssclasses` have meaning: tags and aliases may be a list or a text separated by commas (and for tags spaces); `cssclasses` become style classes of the note.

Editing is text surgery: changing, adding, removing, renaming or retyping a property replaces only the lines of that property (a new property goes before the closing `---`; a note without frontmatter gets one at the top); no other byte moves. A note whose frontmatter is not valid YAML is never edited. Values that would change meaning without quotes (`true`, numbers, dates, text with `: ` or ` #`, a leading `-`, `[`, `{`, `&`...) are written in double quotes; an empty text value is written bare, `name:` (as Obsidian writes a new empty property; it was `name: ""` before 2026-12-11, ISSUES 114 b). A list is written as a block list, **except that a list that was written on one line (`tags: [a, b]`) stays on one line when it is edited** (`tags: [a, b, c]`; the spaces inside the brackets are normalised; an item that holds a comma, a bracket or a brace, a link, a number or another word YAML would read as something else is quoted; since 0.1.0, ISSUES 108). Property names cannot contain `: # " ' [ ] { } ,` or a control or line-break character.

**Vault-wide types.** `.exhaust/types.ini` holds `[types]` with one line `name = type` (`text`, `list`, `number`, `checkbox`, `date`, `datetime` or `links`) for each property whose type the user changed; without a line the type is read from the values (the most common one). *Change type* converts the value of every note that has the property when it fits the new type (a text becomes a one item list, a list becomes its items joined with `, `, a text becomes `[[text]]` links, numbers, dates and checkboxes are only taken when the text already has that form) and leaves the others as they are. *Rename* changes the key in every note that has it and moves the type entry.

## Search

*Since 0.1.0 (sub-slice 4b-i).* The query language (`include/exhaust_search.h`). Terms are separated by spaces (all must match); `OR` between terms; `-` in front of a term, operator or group excludes the notes that match it; `( )` groups; `"..."` is a phrase; `/.../` is a regular expression (PCRE2 with Unicode properties). A plain term matches on parts of words, without regard to case, in the text or in the name of the note; in a result the name match has no position. Operators (each takes a term, a phrase, a regular expression or a group in parentheses): `file:` (the file name), `path:` (the path from the vault), `content:` (the text only), `match-case:` and `ignore-case:` (the case rule of the terms inside; the default is the option `match_case`, off), `tag:` (a tag; `#a` also finds `#a/b`), `line:` (all terms on one line), `block:` (in one block: a paragraph, or one list item), `section:` (under one heading, up to the next heading of any level; the text before the first heading is a section), `task:` (in the line of a task), `task-todo:` (an open task, `[ ]`) and `task-done:` (`[x]`). Property filters: `[name]` (the note has it), `[name:value]` (equal, without regard to case, to the value or to one of the items of a list), `[name:null]` (empty), `[name:>5]`, `[name:<=2024-06-01]` (`>`, `>=`, `<`, `<=`, numbers when both sides are numbers, else text order, which is date order for ISO dates), `[name:a OR b]`. The result of a note is its matches (positions in the editing text and 1-based lines), the count, and whether the name matched. Sort: name A to Z (the default; the name without folder), Z to A, modified new to old, old to new, most matches, fewest matches. At most `max_results` (1000) notes are listed; when the order does not depend on the matches, notes are looked at in that order and the search stops there. The text of the active search is saved in the session file (`[search] text`).

## Saved queries, query blocks and bookmarks

*Since 0.1.0 (sub-slices 4b-ii and 4b-iv).* **Saved queries** are in `.exhaust/queries.ini`: one section `[query.<n>]` for each, in the order they are shown, with `name` (unique without regard to case), `text` (the search, `docs/formats.md#search`), `sort` (`path_az`, `path_za`, `modified_new`, `modified_old`, `matches_most`, `matches_least`, and since 0.1.0 (4d) `created_new`, `created_old`; default `path_az`), and the bool keys `collapse`, `more_context` and `match_case` (default `false`, written only when true). In `name`, `text` and the values of bookmarks, `%`, `#` and line breaks are written as `%25`, `%23`, `%0A` and `%0D` (an INI value loses ` #`). Unknown sections and keys are kept.

**Query blocks.** A fenced code block (backticks or tildes) whose info string is `query` holds a search; its lines are joined with spaces. Reading mode and live preview show, where the block is, the list of results of that search: for each note a list item `- [[Folder/Note|Note]] (n)` with n matches, and unless collapsed the lines of the first five matches (`max_matches`) as quotes with the match marked `==like this==`, `and k more` for the rest; "more context" adds a line before and after each match. A search that cannot be read shows `*Query error: ...*`, no result `*No results.*`. The options (collapse, more context, copy) belong to the displayed list and are not stored in the note.

**Bookmarks** are in `.exhaust/bookmarks.ini` and are written at once after every change (by a worker thread in the application). `[bookmarks]` has `next_id` (ids are never reused). Each bookmark is `[bookmark.<id>]` with `type` (`note`, `heading`, `block`, `search`, `graph`, `group`), `title`, `parent` (the id of the group it is in; absent for the top), and by type `path` (a path from the vault), `heading`, `block` (the id without `^`), `query` (the search text, or the graph settings written as `key=value` pairs separated by `;`). The order of the sections is the order of display; the bookmarks of a group are the sections whose `parent` is its id. Renaming or moving a note or folder updates `path` of its bookmarks. Unknown sections and keys are kept.

## Panels and dialogs

*Since 0.1.0 (sub-slice 4c).* The panel shown on each side is kept in the session file as `[layout] open_panels`: `left:files`, `left:search`, `left:bookmarks`, `right:backlinks`, `right:outgoing`, `right:tags`, `right:properties`, `right:fileprops` (since 4d), `right:outline`, `right:footnotes` (one for each side). A panel whose feature switch (`[features]`: `files`, `search`, `bookmarks`, `backlinks`, `outgoing_links`, `tags_view`, `properties_view`, `outline`, `footnotes`) is off has no tab on the strip. The quick switcher uses `[quick_switcher] show_existing_only` (no "Create" row, Enter creates nothing) and `show_attachments` (other files than notes are listed); the command palette lists every command of the table, pinned ones (`[command_palette] pinned`, command ids separated by commas, in that order) first when the query is empty and above the others when it is not, and commands that cannot run now in the muted color. The page preview (`[page_preview]`) shows the section under a heading, the block of a `^id`, or the start of the note, after the pointer rests for 450 ms; the `ctrl_required_*` switches say where Ctrl must be held (`links_panels`: Backlinks and Outgoing links, `bookmarks`, `reading_view`, `editing_view`). `[backlinks] show_at_bottom` shows the linked mentions under the open note.

**Renaming** (`app.rename-file`, `F2`; `app.move-current-file-to-another-folder`). `[files] auto_update_links` (*Keep links working when a note is renamed*, on by default) says whether the links that point at a renamed or moved note or folder follow it at all; off, they are never changed, whatever `link_update` says. With it on, `[files] link_update` says how: `automatic` (the default since 2026-12-10: they are updated at once, without a question), `ask` (a dialog says how many links in how many notes will change and offers *Update links*, *Don't update* and *Cancel*) or `off`. Links are rewritten after the move, from the index as it was before it (docs: "Index"); the change is made in the files, and notes that are open pick it up the way they pick up any outside change. **Reliability (2026-12-10, the owner asked that it be entirely reliable):** (1) while the links are written, what the file watcher reports (the move itself) is held from the indexer and one full sync follows, so the index cannot see the move first and send a link by name to another note of the same name; (2) a rename made before the index is ready (a big vault just opened) waits for it and then happens, instead of moving the file and leaving every link behind; a rename made while another is still being finished waits for it, in order; a plugin's `vault.rename` likewise; (3) besides the notes the index lists, every note of the vault that names a moved file (blind to ASCII case, or with its spaces as `%20`) is read and its links rewritten, so a link the index has not read yet (typed a moment before, written by another program) is updated too (for a move of at most 256 files); (4) a Markdown link keeps its `./`; (5) only the links' targets change: code spans, fenced code and text that is not a link are never touched. (6) *since 2026-12-11 (ISSUES 154):* a wikilink written relative to its note (`[[./Note]]`, `[[../Note]]`) stays relative: it is written again from the note's folder to the new place (`./` kept when the new place is in or below that folder); (7) in `.base` files, `link("X")`, `hasLink("X")`, `[[X]]` and `inFolder("Folder")` that name the moved note or folder follow it (only the quoted name changes; the rest of the file is kept byte for byte). Still not rewritten: a wikilink whose path goes through `..` in its middle (`[[Sub/../Note]]`), and the names inside a link's alias.

*Since 0.1.0 (sub-slice 4d).* **The explorer menu** is opened by a right click on a row of the file explorer (an empty area is the vault folder) and by the *More* button of its toolbar (the selected row). For a note: *Open in new tab*, *Rename...*, *Move to folder...*, *Delete*, *Copy path from the vault*, *Copy path from system root*, *Open in default app*, *Show in file manager*; for a folder: *New note in this folder*, *New folder in this folder* and the same actions except *Open in new tab* and *Open in default app*; for the vault folder: the two *New* entries, *Copy path from system root* and *Show in file manager*. *Delete* asks first when `[files] confirm_delete` is true (the question says where the file goes: `[files] trash_mode`: the system's trash, `.trash` in the vault, or nowhere) and closes the tabs that show the file; the explorer never deletes anything without it. *Rename*, *Move* and a **drag** of a row onto a folder row (or onto the empty area below the rows, the vault folder) use the link-safe flow above, so `[files] link_update` applies; a drag onto the row's own folder or into itself does nothing, and a press without movement is a click. The page preview works on notes of the explorer (`[page_preview] ctrl_required_files`), on the rows of the outline (`ctrl_required_outline`) and on tab headers (`ctrl_required_tab_header`). **`](` suggestions:** typing `(` right after `]` lists the notes and files whose name fits what is typed; accepting one writes the path from the vault, with space, `(`, `)`, `%`, `<` and `>` written `%20`, `%28`, `%29`, `%25`, `%3C` and `%3E`, and the closing `)`. **Created sorts:** the explorer's *Sort* button also cycles through creation time (`sort_by = created`); search and saved queries sort by `created_new` and `created_old` (the file's creation time where the file system keeps one, else equal and the path order). **The properties of the open note** are the panel `fileprops` (command `properties-view.show-file-properties`, feature `properties_view`): *Add* (name, then value; the type is the vault's for that name, else text), *Edit* (a checkbox flips, a list takes items separated by commas), *Type* (also written to `.exhaust/types.ini`) and *Remove*; each is a text edit of the note's front matter that changes only the lines of that property, as one undo step.

**Shortcuts of the dialogs.** Up and Down move in the list of a dialog, Enter accepts, Escape closes; in the quick switcher Shift+Enter always creates the note named by the text; in the command palette Ctrl+Space pins or unpins the selected command. In a list: Up, Down, Home, End, Page Up, Page Down, Enter or Space activate, Left and Right close and open a row with an arrow.

## Dropping files into a note (attachments)

*Since 0.1.0.* `include/exhaust_attach.h`, `src/import/attach.c`, the pane hook `drop_attach` and the message `MSG_ATTACH` in `src/main.c`. A file dragged from the desktop and dropped on the text of a note that is open for editing (live preview or source) is **copied** into the vault and a link to the copy is written where it was dropped. Nothing is moved, and the dropped file is only read.

- **Where the copy goes** (`[files] attachment_location`): `vault` the top folder of the vault; `folder` the folder `attachment_folder` (a path inside the vault; made when missing); `same_folder` the folder of the open note; `subfolder` the folder `attachment_subfolder` inside the folder of the open note. A folder setting that is empty, absolute, holds `..` or a backslash, or names `.exhaust` or `.trash` is not used: the copy goes to the top folder of the vault.
- **The name** is the dropped file's name; a name a note could not have (`# ^ [ ] |` or `:`, a reserved Windows name, more than 120 bytes) has those characters replaced by `_` and is cut. A file of that name already there is **never replaced**: the copy is `name 2.ext`, `name 3.ext` and so on (also when the system folds the case of a name).
- **The copy** is written under a temporary name in the same folder and moved into place without replacing (so a crash leaves no half file under the real name), in blocks, on a thread of its own: the interface never waits for the disk. A dropped folder or a file that cannot be read is refused with a line in the status bar and nothing is written. There is no size limit but the disk.
- **The link** is an embed (`![[name.ext]]`, or `![](name.ext)` with wikilinks off) for a picture, an audio file, a video file or a PDF (they show in reading mode, see *Embeds*) and a link (`[[name.ext]]` or `[name.ext](name.ext)`) for any other file. **Since W8 the target follows `link_format`** (*Links the way you ask (W8)*): by default the name alone when no other file of the vault has it, else the shortest end of the path that is not shared, so the link cannot match another file with the same name (before W8 a copy outside the top folder was written with its whole path). It is inserted at the place of the drop (the caret goes there first) as one edit, followed by nothing: the user's text is never replaced. If the note was closed while the copy ran, the file stays and the status bar says where it is.
- **Several files** dropped together make one copy and one link each, one per line when more than one.
- **Pasting a picture.** Paste (`Ctrl+V`, `Cmd+V`, the paste command) in a note open for editing, when the clipboard has **no text** and has a picture, saves the picture as an attachment and writes its link at the caret, as a drop does. The picture is asked of the system clipboard as `image/png`, then `image/jpeg`, `image/webp` and `image/bmp` (the first the clipboard offers is used, its bytes saved as they are, never converted); the name is `Pasted image YYYYMMDDHHmmss.png` (the extension of the type; the local time; the same number rules if it exists); the place is the same as for a dropped file; the link is `![[...]]`. A clipboard with text pastes the text, as before: a picture that comes with text (a web page's *Copy image*) is not taken. The picture is read on the interface thread (as the text is) and written on the thread of the copy. Where the system offers no such type (on Windows, a clipboard that holds only the older bitmap format of some programs) paste does nothing and the status bar says there is no picture on the clipboard; this is not tested on Windows.
- **Since W8:** the command `editor.insert-attachment` (*Insert attachment*) opens the system's file dialog and copies the chosen files in as a drop does; the link text follows `use_wikilinks` and `link_format` (*Links the way you ask (W8)*).
- **Not done in 0.1.0:** dropping onto reading mode, a canvas or a graph (the status bar says a drop needs a note open for editing), renaming links when an attachment is renamed later (that is the link-safe rename).

## Vault folders that Exhaust owns

Inside a vault, `.exhaust` holds Exhaust's own plain-text files (settings, themes, snippets, hotkeys, workspaces, plugins) and `.trash` holds notes deleted with `trash_mode = vault_trash` (the deleted file keeps its path relative to the vault). Both are hidden from the file explorer, search, links and the graph. Other names that start with a dot are hidden from the explorer and never indexed.

## File recovery snapshots (7e)

Snapshots are the *history* of a note: earlier saved versions you can look at and restore. They are separate from the recovery journal (crash safety). Both are user data in the OS local-data folder, never in the vault and never in the cache.

**Where and how named.** `<local-data>/Exhaust/vaults/<vault-id>/recovery/`, one file per snapshot, named `<note>.<YYYYMMDD-HHMMSS>.<kind>`:
- `<note>` is the vault-relative path with each `/` written `__` and each `_` written `_u` (so the name tells one note from another);
- the stamp is the local time the snapshot was taken;
- `<kind>` is `snap` for a snapshot taken by the interval and `bak` for the other side of a conflict (the text of the file that was on disk, or the editor's text, copied before the user's choice replaced it; see the conflict banner). The bytes are those of the file, never altered.

A file in this folder whose name does not have this shape is ignored. (Before 7e a conflict copy was named with a single `_` for `/` and no `_u`; those files stay where they are and are not listed.)

**When a snapshot is taken.** On the thread that saves notes, after a note was written to disk: if File recovery is on (`[features] file_recovery`) and the note has no snapshot newer than `[file_recovery] interval_minutes`, the text just written is copied. The first time a note with no snapshot at all is saved, the text it had on disk *before* the save is copied first, so there is always an earlier version to go back to. Nothing is copied when the text is the same as the newest snapshot's. A new note nothing was typed into has none.

**Pruning.** When a vault opens and then once an hour, snapshots of kind `snap` older than `[file_recovery] history_days` days are deleted (a value below 1 counts as 1). Snapshots of kind `bak` are never deleted automatically: they hold text the user may not have decided about. *Clear history* on the File recovery page (after a confirmation) deletes every `snap`; it says that conflict copies stay.

**Seeing and restoring.** `file-recovery.open-local-history` lists the snapshots of the active note, newest first, each with its date and time, its size and how many lines it differs from the note now (a conflict copy says so). *Since 2026-12-09 (ISSUES 50):* a snapshot that is not valid UTF-8 or holds a NUL byte is listed too, marked *not UTF-8*, and is shown and restored with each invalid byte and each NUL as U+FFFD (the list says so); the snapshot file itself is not changed. Choosing one shows the changes (a unified diff of that version against the note, in the editor, read only) with *Restore this version* and *Back*. *Restore* first takes a snapshot of the note as it is now (kind `snap`), then replaces the buffer's text as one edit (Undo brings the text back, and the note is saved by the usual autosave); it never writes the note file itself.

## Note text on disk

A note is a UTF-8 file. Exhaust refuses to open a file that is not valid UTF-8 (it shows a message and never writes to it). A leading UTF-8 byte-order mark and the line-ending style are remembered per note and written back unchanged: a file whose line breaks are all CRLF is edited with LF in memory and saved with CRLF; a file that mixes line-ending styles (or contains lone CR characters) is edited and saved byte for byte, with the line-ending characters left alone. Saving writes a temporary file next to the note, flushes it to disk and renames it over the note; if the note is a symbolic link, the file it points to is replaced and the link is kept; file permissions are kept.
