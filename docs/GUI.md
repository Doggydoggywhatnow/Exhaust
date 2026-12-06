# GUI review: Exhaust against the reference screenshots

Written 2026-12-06 from `dev`. **Exhaust** pictures: a Release build run with scripted input at 1100 by 750 (software renderer, Exhaust Dark, a fresh XDG folder, a small vault), kept in `docs/gui-shots/` (`exhaust-edit.png`, `exhaust-read.png`, `exhaust-todo.png`, `exhaust-graph.png`, `exhaust-settings.png`). **Reference:** the Obsidian screenshots in `screenshots/` (layout only: AGENTS.md forbids copying their icons, art or wording). Nothing here is built yet. Each item says what we see, what the reference does, and what to change. The rough priority is **A** (seen at first glance), **B** (seen within minutes) or **C** (polish). Many items fit D11 (the design pass in `NEXT.md`).

## 1. The whole window

1. **A: The purple bar down the left of the main text view.** A thick accent line runs the full height of the editor (the focus bar, `exhaust-edit.png`, `exhaust-todo.png`). The reference has no such line: the focused pane is shown only by its active tab. Remove the bar or make it a 1 px hairline in a muted colour. It also crowds the heading's fold arrow, which sits on top of it.
2. **A: The status bar.** Exhaust has a full-width bar across the bottom. Its left end shows the note's vault path, touching the window edge with no padding. Its right end shows "Live preview", "Saved" and "84 words, 505 characters" as plain words. The reference (`preview-status-bar.webp`, `unresolved-link.png`) has a small, low-contrast cluster in the bottom-right corner only: backlink count, a mode icon (a pencil), words and characters. It has no path and no "Saved". Make it a compact cluster on the right. Show the mode as an icon with a tooltip, and show "Saved" only briefly or as an icon.
3. **B: Boxed icon buttons everywhere.** The ribbon, the explorer toolbar, the right sidebar's toolbar, and the gear and wand on the graph all draw a border or filled box around each icon. The reference draws flat icons and gives them a soft background only on hover or when active. Drop the resting border.
4. **B: Where the controls sit.** In Exhaust, the left ribbon holds search, graph, canvas and command palette at the top. At its bottom it has a pencil, two sidebar toggles, a theme sun and the settings gear. The reference puts the left-sidebar toggle at the top left. It puts the right-sidebar toggle at the right end of the tab strip, and help and settings beside the vault switcher (`editing.webp`). Move the sidebar toggles to those places. Move settings and help next to the vault button. Keep the ribbon for actions. The two sidebar icons in the ribbon also look almost the same; with the toggles moved, they go away.
5. **B: The vault switcher.** At the bottom of the explorer it reads "vault" in small grey text, with no icon. The reference shows the vault name with an up/down chevron, and help and settings icons on the right. Show the name at the normal UI size, with the chevron, as a button.
6. **C: The window's own title area.** In the reference the tab strip is also the title bar, with minimise, maximise and close at its right. A scripted run cannot show what Exhaust does on a real window manager: check it by hand (P17 in `PARITYPLAN1.md`).

## 2. Tabs and the pane header

7. **A: The tab strip** (`tab-strip.webp`). Exhaust tabs are as wide as their title and packed to the left, and every tab has a close cross. In the reference, all tabs share the strip in equal slots and cut long titles with an ellipsis. The active tab is raised and lighter, and it is the only one with a close cross (others show theirs on hover). Then come a plus, a chevron with the tab list, and the right-sidebar toggle. The plus and chevron already exist. Change the slot sizing and the close-on-hover behaviour (W2's rules stay: cut titles once, not on every change).
8. **B: The tab icon for views.** A graph tab in the reference starts with the graph icon. Exhaust shows the plain word "Graph" (`exhaust-graph.png`). Give non-note tabs (graph, canvas, base, settings, PDF) their icon.
9. **B: The breadcrumb.** The pane header shows only the note's name ("The Loud House"). The reference shows the folder path as clickable parts: "Spaghetti / Ports / The Loud House", with the last part brighter. Show the path. A click on a folder reveals it in the explorer.
10. **C: The back and forward arrows** are about as bright as the title even when there is nowhere to go. Dim the one that cannot be used.

## 3. The file explorer

11. **A: The highlighted row is not the open note.** With "To Do" open, the row "IRL" is highlighted (keyboard focus or the first row) and "To Do" is not. The reference highlights the **open note's** row, using a soft rounded background. Keep the keyboard-focus ring separate, and show it only when the tree has focus from the keyboard.
12. **B: The toolbar above the tree** (new note, new folder, sort, collapse, more). It is boxed and fills the width oddly. The reference has five small flat icons, centred. See item 3.
13. **C: Row density.** Exhaust rows are about 30 px with a larger font. The reference uses about 21 px rows with smaller, dimmer text, so long trees fit. Offer the density through a theme token (`sizes.tree_row`), not a fixed number.
14. **C: Nesting guides.** The reference draws a faint vertical line for each open folder level (`file-tree-top-level.png`). Exhaust draws none.

## 4. The main text view

15. **A: Unresolved links look the same as resolved ones.** In `exhaust-todo.png`, "create a link" (no such note) is drawn exactly like "The Loud House" (it exists): purple and underlined. The reference (`unresolved-link.png` against `resolved-link.png`) dims an unresolved link and shows no underline. Use a separate theme token (`colors.link_unresolved`, or the existing token if there is one) in the editor, the reading view and the backlinks snippets.
16. **B: The text column.** With readable line length on, the reference centres the text column in the pane with equal margins (`preview-status-bar.webp`). Exhaust starts the text near the left edge. The table in reading mode is also wider than the text above it (`exhaust-read.png`). Centre the column, and keep tables, pictures and blocks inside it, scrolling a wide table sideways.
17. **B: Tables in live preview.** "First Appearance" wraps in a narrow column while "Animal" has room to spare. Column widths should come from the content, as the reading view does (where the same table is better). The reference also draws faint cell borders and a header background. Exhaust draws only row lines.
18. **B: Checkboxes.** Exhaust draws sharp purple outlined squares that sit low against the text. The reference uses larger, rounded, grey squares centred on the text, with a filled accent box and check when done. Use the theme's radius and border tokens and centre the box on the line.
19. **B: Digits.** Body text shows a slashed zero ("2Ø16", "Version Ø.Ø.Ø" in settings). That looks like a code font in prose. Turn off the font's slashed-zero form in text and interface fonts (a HarfBuzz feature, `zero` off, or the Atkinson variant), and keep it for monospace.
20. **C: The heading's `#` in live preview** is drawn large and grey right next to the heading text. That matches the reference's behaviour, but its colour is too strong. Use the faint markup colour.
21. **C: Spelling marks inside link text** ("Chris Savino"). The reference does not mark names inside links. Skip spell check inside link text, or at least inside external links.
22. **C: The inline title over an H1 of the same name** is the same in the reference, so there is nothing to change. Only check that their spacing matches `new-note.png`.

## 5. The right sidebar (backlinks)

23. **A: Raw Markdown in the snippets.** Backlink snippets show `Links to [[To Do]] and [[The Loud …`. The reference renders the snippet: link text without brackets, with the match highlighted. Render snippets with the inline renderer, or at least strip `[[` and `]]` and highlight the linked text.
24. **B: The "Unlinked" button** floats over the toolbar row and overlaps the "5 linked mentions" header. In the reference, "Linked mentions" and "Unlinked mentions" are two collapsible section headers, each with a count badge. Make them headers.
25. **B: Mixed arrows.** The sidebar uses small filled triangles (▾) while the explorer uses line chevrons. Use the same chevron icon everywhere.
26. **C: "No note is open"** at the top, plus "No other note links here", when a graph or settings tab is active. Show one centred, dim empty-state line.

## 6. Graph

27. **B: Labels collide** at the default zoom ("Beta", "To Do" and "Delta" overlap their edges, `exhaust-graph.png`). The reference shows no labels at that zoom and fades them in as you zoom (`graph-view.webp`). Lower the default label opacity, fade labels in over a zoom range, and keep the hovered node's label at full strength.
28. **C: The gear and wand** are boxed (item 3). In the reference they are flat icons in a small floating group.

## 7. Settings

29. **A: Settings open as a tab in the main pane**, squeezed between the explorer and the backlinks (`exhaust-settings.png`). The reference opens a large modal window over everything, with the page list on the left and the page on the right (`settings.png`, `settings/*.png`). Open settings as a modal of about 80 % of the window (a pop-out on a small screen). Keep the tab as an option if wanted.
30. **A: Icons in the page list.** Some pages have an icon and others have none (Theme, Export to PDF, Hotkeys, Plugins and every entry under "Core plugins"), so the labels do not line up. Some icons are wrong: Appearance shows a terminal prompt, Interface a pencil, Editor a list. Give every entry an icon that fits it, all in the same column.
31. **A: "Not in this version" looks like a button.** Stub rows show a bordered button labelled "Not in this version", which invites a click. The reference shows a control at the right of each row. Show a stub as a disabled control (a greyed switch) with "Not in this version" as dim text under the description.
32. **B: Row layout.** Exhaust puts each setting in a rounded card, with the control **below** the description. The reference uses flat rows: name and description on the left, the control **on the right** of the same row, and a thin divider between rows. Group headings sit above, with no card around them. This halves the height of every page.
33. **B: The search box** has a separate "Search" label above an empty field. In the reference the field has a magnifying-glass icon and placeholder text inside it.
34. **C: The section labels** ("Options", "Core plugins") are grey and bold at the item size. In the reference they are smaller headings with more space above.

## 8. Menus and popups (not captured here: check with `rdown`)

35. **B: The note's right-click menu** should follow `note-context-menu.png`: icons on every entry, groups separated by lines, "Copy path" with a submenu, and Delete in the danger colour. The popup supports icons, separators and `danger` (`ExMenuItem`). Check that every entry of `ex_panels_file_menu_at` sets an icon, and that the menu opens next to the row, not centred.
36. **C: Popup shape:** rounded corners, a soft shadow, and an 8 px inner padding, as in the reference.

## 9. How to check each change

- Take the same pictures again with the script in `docs/gui-shots/` (the commands are in AGENTS.md, *Look at the real program*: `wait`, `shot`, `key mod+e`, `key mod+g`, `key mod+comma`). Put the old and new pictures side by side in the commit or the PR.
- Every change uses theme tokens (`no_color_literals`). Check light, dark and both high-contrast themes, at 100, 150 and 200 % (D11).
- The tab strip, explorer and settings changes keep `long_names`, `frame_budget` and the accessibility dump passing. Never cut titles again on every frame (agent v.08's 40 ms trap).
- Show the user a screenshot before changing how text looks (ISSUES 89).

## 10. Suggested order

1. Items 1, 2, 15, 11, 23: the five things the eye meets first, each small.
2. Items 3, 4, 5, 7, 9: the shell (flat icons, where the buttons live, tab slots, breadcrumb).
3. Items 29 to 33: settings as a modal with flat rows.
4. The rest, as part of D11.
