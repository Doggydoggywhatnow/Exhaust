# Screenshots

Reference screenshots of the layout Exhaust aims for.

## Graph view

![Graph view](graph-view.webp)

On the far left, a bar of utilities. Next to it, the files as a tree of the vault's real folders, but sorting and grouping happen inside the app and never change anything on disk. In the middle, a graph view showing the links between notes. On the right, an open note for reference.

## Editing

![Editing](editing.webp)

Everything is the same, except the graph view is now an active note being edited, and the note on the right serves as a reference.

## Vaults

The vault button at the bottom left of the file tree lets the user switch between which set of Markdown files to use.

## Settings

![Settings](settings.png)

The settings menu to follow. A search box sits at the top. Below it, Options: General, Appearance, Interface, Editor, Files and links, Hotkeys, Keychain, Core plugins and Community plugins. Below that, one entry for each core plugin: Backlinks, Canvas, Command palette, Daily notes, File recovery, Note composer, Page preview, Quick switcher, Sync, Templates and Unique note creator.

## Hotkeys

![Hotkeys](hotkeys.png)

The hotkeys list to follow. One row per command, in alphabetical order, with the command name on the left. On the right of each row is a shortcut chip, or "Blank" when none is set, and a plus button to add another shortcut. A chip with a shortcut has a cross to remove it. Examples in the screenshot: Toggle reading view (Ctrl + E), Undo close tab (Ctrl + Shift + T), and many commands with no shortcut, such as Toggle numbered list, the highlight colors, Toggle spellcheck, Toggle stacked tabs, Unique note creator and Zoom in and out.

## Settings pages

Full-page screenshots of 28 settings pages, in `settings/`. **These are the guideline for what Exhaust's settings should look like**: follow their layout, grouping, order and the options they offer, as in the README's Settings section. As with the other screenshots, copy the layout and the list of options, not the artwork or text.

- **Options:** `general-settings.png`, `appearance-settings.png`, `interface-settings.png`, `editor-settings-pt-1.png`, `editor-settings-part-2.png`, `files-and-links-settings-pt-1.png`, `files-and-links-pt-2.png`.
- **Hotkeys:** `hotkeys-1.png` to `hotkeys-9.png`, the complete list across nine pages, in alphabetical order.
- **Built-in features:** `core-plugins-pt-1-settings.png` and `core-plugins-pt-2.png` (the list of features with their switches), then one page each for `backlinks-settings.png`, `canvas-settings.png`, `command-pallete-settings.png`, `daily-notes-settings.png`, `file-recovery-settings.png`, `new-note-creator-settings.png`, `note-composer-settings.png`, `page-preview-settings.png`, `quick-switcher-settings.png` and `template-settings.png`.

## Vault manager

![Vault manager](vault-manager.png)

This is what managing the vault should be like in Exhaust. A list of known vaults sits on the left, each with its name, its folder and a three-dot menu for actions such as rename, move and remove. On the right are the ways to add one: create a new vault under a folder, open an existing folder of Markdown files as a vault, and (in Obsidian) open a vault from its sync service, which in Exhaust is an *(optional, later)* stub. A language choice sits below them.

## Unresolved link

![Unresolved link](unresolved-link.png)

An example of a simple link on the graph view and the text view, without the link being to a fully created file. In the note "Welcome", the text `[[create a link]]` is a wikilink to a note that does not exist yet. In the text view the link is shown dimmed, with its brackets visible while the cursor is on it. In the graph view it appears as a small, faint node labeled "create a link", joined by a line to the "Welcome" node. Creating the note later turns it into a normal node. The status bar at the bottom right shows the backlink count, word count and character count.

## Resolved link

![Resolved link](resolved-link.png)

The same note compared with the unresolved link above: here the link is to an existing file. The note "create a link" now exists and appears in the file tree beside "Welcome". In the text, the link shows as underlined, brightly colored link text without visible brackets, instead of the dimmed `[[create a link]]`. In the graph, its node is brighter than the faint unresolved node, still joined to "Welcome". Compare this with the unresolved link to see how Exhaust should tell the two apart.

## A new note

![A new note](new-note.png)

What a new note looks like in Obsidian when only the header has been written to. The title at the top is the note's name, shown larger than the text and also in the tab bar; typing it names the file (here "This is a New Note in Obsidian."), and the text area underneath is empty. Exhaust does the same: the inline title is the file name, and changing it renames the note and updates the links to it.


## Right-clicking a note

![The menu of a note](note-context-menu.png)

The drop-down Obsidian shows when a note in the file list is right-clicked. It opens next to the note, not in the middle of the window, in groups: Open in new tab, Open to the right, Open in new window; Make a copy, Move file to, Bookmark, Merge entire file with; Copy path (with a submenu); Open version history; Open in default app, Show in system explorer; Rename, and Delete in red. Each entry has an icon. Exhaust's menu follows this layout, with its own icons and wording.

## The file explorer with several top-level folders

![Several top-level folders and one loose note](file-tree-top-level.png)

A mock-up of how the file list should look. There is no single root folder: any number of folders sit at the top level, side by side (IRL, Projects, Questions, Spaghetti), and a note can sit at the top level too, outside every folder ("To Do"). A chevron marks a folder, pointing right when it is closed and down when it is open (Questions is open); a note has no chevron and no ".md". Folders can be made at the top level or inside another folder, and notes and folders can be dragged between folders and out to the top level.

## The preview editing panel with the status bar on

![Preview editing panel with the status bar shown](preview-status-bar.webp)

Reference of what the preview text editing panel should look like with the word count and other miscellaneous information toggled on and displayed in the bottom right corner.

## The tab strip

![Tab strip with many tabs open](tab-strip.webp)

Reference of what the tabs should look like. All tabs share the strip's width in equal slots. A title that does not fit is cut short with an ellipsis. The active tab is raised and lighter than the strip and is the only one that shows a close button. Graph tabs carry a graph icon before their title. At the right end of the strip are a plus button for a new tab, a chevron that opens a list of the tabs, and a button for the sidebar, followed by the window controls. Under the strip is the pane header: back and forward arrows, the path of the open note, the reading and editing switch and the three-dot menu.
