# Hand tests for R1, R2 and R3 (the owner's passes)

Written 2026-12-05. Each line is "do this, expect that"; write what you saw, with the system and the date, under *Findings* at the end, or send it as short messages and the agent will number it in `ISSUES.md` (the round B1 then works through it). Nothing here needs a developer's tools.

## Where to get what

- **A program to run.** On the CI run of `dev` (GitHub, *Actions*, the newest green *CI*), the artifacts **`exhaust-plain-build-Windows`** and **`exhaust-plain-build-macOS`** are the install folder of the plain build (`bin/exhaust.exe` or `bin/exhaust` and the licences; not an installer, not signed: Windows SmartScreen and macOS Gatekeeper will warn, choose *Run anyway* / *Open anyway*). On Linux use the AppImage the agent sends, or the artifact of the `build (ubuntu-latest)` job built the same way.
- **The PDF add-on.** The artifacts **`addon-pdfium-linux-x64`** and **`addon-pdfium-mac-arm64`** hold `libpdfium.so` / `libpdfium.dylib` and PDFium's licences. Put the library in a folder named **`addons`** that sits **next to the program file itself**, so `bin/addons/libpdfium.so` (or `libpdfium.dylib`) when the program is `bin/exhaust`. No Windows add-on is built yet (R1 is Linux and macOS first); say so if you are on Windows and the agent will add it.
- **libmpv.** Linux: `sudo apt install libmpv2` (or your distribution's package). macOS: `brew install mpv`. Windows: not built yet. Without libmpv a video says "Open externally": that is the right behaviour, check it once first.
- **A vault with real files.** Any vault you have; for R1 also a PDF with a web link, a PDF with several pages and an outline, a short video (`.mp4` or `.webm`) and an audio file (`.m4a` or `.mp3`).

## R1: the real PDF viewer and video player

Done when: the lines below pass on each system you have, and the "no request" check is done once.

1. **Without the add-on.** Open a PDF from the file list. Expect: a message that the PDF add-on is not installed and a button *Open externally* that opens it in your system's own program. Same for a video.
2. **With the PDF add-on.** Put the library as above, restart, open the PDF. Expect: the first page drawn sharp, the page count, the outline (bookmarks) if the file has one; scroll with the wheel, jump with the outline, zoom in and out, search (`Ctrl+F` in the viewer): every hit is marked, *Match case* changes the hits, Next goes to the next hit and on to the next page.
3. **Text.** Select text across a line and copy it: paste it in a note, it reads as the PDF does (accents right, no missing letters).
4. **Links.** A link inside the document jumps to its page. A link to a **web address does not open by itself**: the program asks first, and *No* does nothing.
5. **No request.** Turn the network **off** (aeroplane mode, unplug, or a firewall that blocks the program) and open the same PDF: everything above works the same, and nothing complains. If you can watch connections (Little Snitch, the firewall's log, `ss -tp`), the program makes **none** while you read a PDF, including one with a link and one with a script inside.
6. **A damaged PDF.** Open a file that is not a PDF but is named `x.pdf` (rename a text file): a message says it cannot be read; the program goes on.
7. **Video, with libmpv installed.** Open the video: the first frame is drawn at once, paused. Space plays and pauses, the bar seeks (click and drag), the volume works, at the end it stops on the last frame and Space plays it again from the start. Resize the pane while it plays: the picture follows and stays sharp, the interface stays responsive.
8. **Audio.** An `.m4a` plays (it is the one libmpv plays; `.wav`, `.flac`, `.mp3` and `.ogg` use the built-in decoders). With no sound device (a virtual machine) it must still say "playing" and move the position, not fail.
9. **A file libmpv cannot play** (a renamed text file): a message, no crash.
10. **Close while playing.** Close the tab of a playing video: the window does not freeze and the sound stops.

## R2: a screen reader reads the program

Use **Orca** (Linux; start it with `Super+Alt+S`, or *Settings, Accessibility*), **NVDA** (Windows, free) and **VoiceOver** (macOS, `Cmd+F5`). Start the program with the reader already running. The whole pass is about 30 minutes for each system. Known gaps (ISSUES 53, written before anyone tried): rows of the file list and the tree cannot be *pressed* by the reader (use the keyboard), the first 2,000 rows only are exposed, setting the text of a field and scrolling by the reader are not routed. Do not stop at them: write down everything else.

1. **The window.** Focus the program: the reader says the program's name and "Exhaust". Move through the window with `Tab`: each stop says a **name** and a **role** (button, edit, list item, tab). Expect no stop that says only "unlabelled", "group" or nothing.
2. **The ribbon and the buttons.** Tab to each ribbon button: its name is read ("Open graph view", "Settings" …); `Enter` or `Space` presses it.
3. **The file list.** Move into it with the arrow keys: each row says its name, whether it is a folder and whether it is open; `Enter` opens a note. (Pressing with the reader's own command is a known gap.)
4. **The editor.** Open a note and read it with the reader's read-all command: the text is read. Type a sentence: the characters are echoed. Move by line and by word with the arrow keys and `Ctrl+Arrow`: the reader says what the caret passes. Select with `Shift+Arrow`: "selected" is said.
5. **The title.** Click the note's title: it is an edit field with its name; rename it, `Enter`.
6. **Tabs.** Open three notes: the tab strip says the tab names and which is selected; `Ctrl+Tab` says the new tab's name.
7. **Dialogs and messages.** Delete a note: the dialog's title, its text and its buttons are read, `Escape` cancels. A banner (a conflict, a recovery) is announced or at least reachable with `Tab`.
8. **Settings.** Open the settings (`Ctrl+,`): the page list is read; on a page each switch says its name and state ("on"/"off"), each field its name and value; a dropdown says its choice.
9. **Reading mode.** `Ctrl+E`: the page is read as headings, paragraphs and links (a heading should say it is a heading; a link that it is a link).
10. **The graph and the canvas.** Open them: say what the reader says. (Both are known to expose little; this tells how little.)
11. **High contrast and zoom.** With the system's high-contrast theme on, the program follows it; `Ctrl+Plus` makes the text larger and the reader keeps up.

## R3: an input method and the clipboard

Use an input method (IME) you can type with: **Chinese** (Pinyin), **Japanese** (Hiragana to Kanji), **Korean** (Hangul). On Linux use IBus or Fcitx; on Windows the system's; on macOS the system's. Each line on each system.

1. **Compose in the editor.** In a note, type `nihao` (Chinese) or `nihon` (Japanese): the text being composed is shown **underlined at the caret**, a list of candidates appears **next to the caret** (not at the corner of the screen), `Space` or a number chooses one, `Enter` commits. The committed text is in the note exactly as chosen.
2. **No pairing and no helpers inside a composition.** With *auto-pair* and *smart lists* on, type a composition that ends with a committed bracket character (for example `「` in Japanese or `（` in Chinese) and then more text: nothing is paired or inserted by the program on the commit (it was agreed that a commit is never paired: `smart_typing` has the case once this pass is done).
3. **Undo.** `Ctrl+Z` after a commit removes the whole committed word in one step; `Ctrl+Y` / `Ctrl+Shift+Z` brings it back.
4. **Selection and composition.** Select a word, start a composition: the selection is replaced by the committed text, not kept.
5. **Backspace in a composition** edits the composition (the reader's pre-edit), not the note, until it is committed or cancelled with `Escape`; `Escape` leaves the note unchanged.
6. **Korean** (which commits a syllable at a time): type a sentence; each syllable becomes text and the caret stays at its end; Backspace takes back a jamo, then the syllable.
7. **The same in the title, the find bar, the quick switcher, the settings search box and a text field of a settings page.**
8. **Long text.** A paragraph of 300 characters typed with an IME at normal speed: no lag you can feel (the interface answers in under 16 ms; tell the agent if it does not).
9. **Copy out.** Select text in a note, `Ctrl+C` (`Cmd+C`), paste into another program (a browser's address bar, a text editor, a chat): the text arrives with its line breaks and accents. Copy from reading mode too.
10. **Paste plain text** from another program into a note: it arrives as typed. `Ctrl+Shift+V` pastes as plain text without formatting.
11. **Paste rich text.** Copy a heading and a list from a web page and paste into a note: with *Paste HTML as Markdown* on (the default) it becomes `#` and `-` lines; with it off, plain text.
12. **Paste a picture.** Take a screenshot to the clipboard and paste into a note: a file is saved where *Attachment location* says and a link `![[…]]` is written at the caret, the note is not otherwise changed.
13. **Drag text** between two panes and from another program into a note: it is inserted at the drop point.
14. **Non-Latin text everywhere it is shown:** a note called `日本語.md` and one called `한국어.md`: the file list, the tab, the title, the switcher and a link `[[日本語]]` show and match the name.

## Findings

(Write them here or send them as messages; the agent numbers each in `ISSUES.md`.)

| System | Line | What happened |
| --- | --- | --- |
| | | |
