#!/bin/sh
# app_scripts (sub-slice 4d): the real program, headless, driven by scripted input (EXHAUST_SCRIPT, see src/main.c), checking what
# ends up on disk: the inline title renames a note on Enter and when it loses the focus, and dragging a note onto a folder moves it.
# Usage: app_scripts.sh <exhaust-binary>
exe="$1"
[ -x "$exe" ] || { echo "usage: app_scripts.sh <exhaust>"; exit 2; }
work=$(mktemp -d "${TMPDIR:-/tmp}/exhaust_app_scripts.XXXXXX") || exit 2
trap 'rm -rf "$work"' EXIT
fail=0
export SDL_VIDEODRIVER=dummy SDL_RENDER_DRIVER=software
export XDG_CONFIG_HOME="$work/cfg" XDG_DATA_HOME="$work/data" XDG_CACHE_HOME="$work/cache" HOME="$work/home"
mkdir -p "$work/cfg" "$work/data" "$work/cache" "$work/home"
# the program keeps its state in XDG folders on Linux and in $HOME/Library on a Mac, so a reset clears both
reset_state() { rm -rf "$work/data" "$work/cfg" "$work/cache" "$work/home"; mkdir -p "$work/cfg" "$work/data" "$work/cache" "$work/home"; }

run() {   # name script-text open-note [text of Home.md]
    vault="$work/$1"
    rm -rf "$vault"; mkdir -p "$vault/Box"
    if [ -n "$4" ]; then printf '%s' "$4" > "$vault/Home.md"; else printf '# Welcome\n\nHello.\n' > "$vault/Home.md"; fi
    printf 'Alpha\n' > "$vault/Alpha.md"
    printf 'Inner\n' > "$vault/Box/Inner.md"
    printf '%s\n' "$2" > "$work/$1.script"
    if [ -n "$3" ]; then export EXHAUST_OPEN="$3"; else unset EXHAUST_OPEN; fi
    if command -v timeout >/dev/null 2>&1; then lim="timeout 60"; else lim=""; fi        # macOS has no timeout
    EXHAUST_SCRIPT="$work/$1.script" $lim "$exe" "$vault" >"$work/$1.log" 2>&1
}
check() {   # description file-that-must-exist file-that-must-not
    if [ -e "$2" ] && [ ! -e "$3" ]; then echo "ok: $1"; else echo "FAILED: $1"; fail=1; fi
}

# the title: click at the end of it, type, Enter
run title_enter 'wait 800
move 420 67
down 420 67
up 420 67
wait 200
text  Two
wait 200
key enter
wait 1500
quit' Home.md
check "the title renames the note on Enter" "$work/title_enter/Home Two.md" "$work/title_enter/Home.md"

# the title: type, then click in the text instead of pressing Enter
run title_blur 'wait 800
move 420 67
down 420 67
up 420 67
wait 200
text  Three
wait 200
move 500 400
down 500 400
up 500 400
wait 1500
quit' Home.md
check "the title renames the note when it loses the focus" "$work/title_blur/Home Three.md" "$work/title_blur/Home.md"

# the title refuses the characters a file name cannot have: typing "a/b:c" gives "abc"
run title_chars 'wait 800
move 420 67
down 420 67
up 420 67
wait 200
text :x/y#z
wait 200
key enter
wait 1500
quit' Home.md
check "the title does not take the characters a file name cannot have" "$work/title_chars/Homexyz.md" "$work/title_chars/Home.md"

# dragging a note onto a folder
run drag_in 'wait 800
move 100 112
down 100 112
move 100 105
move 100 95
move 100 86
wait 100
up 100 86
wait 1500
quit' ""
check "a note dragged onto a folder moves into it" "$work/drag_in/Box/Alpha.md" "$work/drag_in/Alpha.md"

# dragging a note out of a folder, onto the empty space
run drag_out 'wait 800
move 60 85
down 60 85
up 60 85
wait 300
move 110 112
down 110 112
move 110 150
move 110 300
move 110 400
wait 100
up 110 400
wait 1500
quit' ""
check "a note dragged out of a folder onto the empty space goes to the vault folder" "$work/drag_out/Inner.md" "$work/drag_out/Box/Inner.md"

# double click on the name of a folder renames it in place; on the name of a note it does not
run folder_rename 'wait 800
move 90 87
down 90 87
up 90 87
wait 100
down 90 87
up 90 87
wait 300
text Crate
key enter
wait 1500
quit' ""
check "double clicking a folder's name renames the folder" "$work/folder_rename/Crate/Inner.md" "$work/folder_rename/Box"
run note_no_rename 'wait 800
move 90 117
down 90 117
up 90 117
wait 100
down 90 117
up 90 117
wait 300
text Zed
key enter
wait 1000
quit' ""
check "double clicking a note's name does not rename it" "$work/note_no_rename/Alpha.md" "$work/note_no_rename/Zed.md"

# a click on the empty space below the rows selects nothing, so New folder makes a top-level folder
run top_level 'wait 800
move 90 87
down 90 87
up 90 87
wait 200
move 100 500
down 100 500
up 100 500
wait 200
move 93 53
down 93 53
up 93 53
wait 1000
quit' ""
check "New folder with nothing selected makes a top-level folder" "$work/top_level/Untitled folder" "$work/top_level/Box/Untitled folder"

# the sidebars are resized by dragging the strip at their edge, as far as the window allows
run sidebars "wait 800
move 307 300
down 307 300
move 400 300
move 500 300
up 500 300
wait 300
shot $work/sb1.ppm
move 797 300
down 797 300
move 600 300
move 20 300
up 20 300
wait 400
shot $work/sb2.ppm
quit" ""
widths=$(python3 - "$work/sb1.ppm" "$work/sb2.ppm" <<'PY'
import sys
def edge_x(path, y=300):
    d=open(path,'rb').read(); parts=d.split(b'\n',3); w,h=map(int,parts[1].split()); px=parts[3]
    row=px[y*w*3:(y+1)*w*3]
    return w,row
w,row=edge_x(sys.argv[1])
# the first frame: the dark sidebar background to the right of the ribbon line ends where the note column starts; count columns equal to the sidebar color
side=row[(100)*3:(100)*3+3]
n=100
while n<w and row[n*3:n*3+3]==side: n+=1
w2,row2=edge_x(sys.argv[2])
col=row2[(w2-100)*3:(w2-100)*3+3]
m=w2-100
while m>0 and row2[(m-1)*3:(m-1)*3+3]==col: m-=1
print(n, w2-m)
PY
)
set -- $widths
if [ -n "$1" ] && [ "$1" -gt 400 ] 2>/dev/null; then echo "ok: the left sidebar was dragged wider ($1 px)"; else echo "FAILED: the left sidebar was not resized ($widths)"; fail=1; fi
if [ -n "$2" ] && [ "$2" -gt 300 ] 2>/dev/null; then echo "ok: the right sidebar was dragged wider ($2 px)"; else echo "FAILED: the right sidebar was not resized ($widths)"; fail=1; fi

# the pane header (5d): the graph is opened after a note, back goes to the note, and the history is in the session; after a restart forward works
run history_walk 'wait 1000
move 21 53
down 21 53
up 21 53
wait 1000
move 326 50
down 326 50
up 326 50
wait 800
quit' Home.md
hsession=$(find "$work" -name session.ini -newer "$work/history_walk.script" | head -1)
if [ -n "$hsession" ] && grep -q "history_pos = 0" "$hsession" && grep -q "history_0 = Home.md|note|" "$hsession" && grep -q "history_1 = |graph|" "$hsession"; then echo "ok: back in the pane header walked from the graph to the note, and the history is saved"; else echo "FAILED: the pane history (back from the graph)"; fail=1; fi
vault="$work/history_walk"
printf '%s\n' 'wait 1000
move 352 50
down 352 50
up 352 50
wait 800
quit' > "$work/history_walk2.script"
if command -v timeout >/dev/null 2>&1; then lim="timeout 60"; else lim=""; fi
unset EXHAUST_OPEN
EXHAUST_SCRIPT="$work/history_walk2.script" $lim "$exe" "$vault" >"$work/history_walk2.log" 2>&1
if [ -n "$hsession" ] && grep -q "history_pos = 1" "$hsession"; then echo "ok: after a restart forward in the pane header walked on to the graph (the history was restored)"; else echo "FAILED: the pane history after a restart"; fail=1; fi

# the pane menu (5d): the three-dot button of the header; its entries do what they say
run menu_right 'wait 1000
move 777 50
down 777 50
up 777 50
wait 1000
move 790 80
down 790 80
up 790 80
wait 2000
quit' Home.md
msession=$(find "$work" -name session.ini -newer "$work/menu_right.script" | head -1)
groups=$(grep -c '^\[group\.' "$msession" 2>/dev/null)
if [ "${groups:-0}" -ge 2 ] 2>/dev/null; then echo "ok: Open to the right in the pane menu made a second pane"; else echo "FAILED: the pane menu's Open to the right ($groups panes)"; fail=1; fi
run menu_bookmark 'wait 1000
move 777 50
down 777 50
up 777 50
wait 400
move 790 240
down 790 240
up 790 240
wait 1000
quit' Home.md
if grep -rqs "Home.md" "$work/menu_bookmark/.exhaust/bookmarks.ini"; then echo "ok: Bookmark in the pane menu bookmarked the note"; else echo "FAILED: the pane menu's Bookmark"; fail=1; fi
run menu_close 'wait 1000
move 777 50
down 777 50
up 777 50
wait 1000
move 790 346
down 790 346
up 790 346
wait 2000
quit' Home.md
csession=$(find "$work" -name session.ini -newer "$work/menu_close.script" | head -1)
if [ -n "$csession" ] && ! grep -q "path = Home.md" "$csession"; then echo "ok: Close in the pane menu closed the tab"; else echo "FAILED: the pane menu's Close"; fail=1; fi

# a note in the right sidebar (5e): moved there from the pane menu, edited there and saved; after a restart it is still there and moves back
run sidebar_edit 'wait 1000
move 777 50
down 777 50
up 777 50
wait 800
move 790 307
down 790 307
up 790 307
wait 1200
move 900 400
down 900 400
up 900 400
text  Typed here
wait 2500
quit' Home.md
if grep -q "Typed here" "$work/sidebar_edit/Home.md"; then echo "ok: a note moved to the right sidebar takes typing and is saved to its file"; else echo "FAILED: typing in a note in the right sidebar"; fail=1; fi
ssession=$(find "$work" -name session.ini -newer "$work/sidebar_edit.script" | head -1)
rg=$(grep "^right_group = " "$ssession" 2>/dev/null | sed 's/.*= *//')
if [ -n "$rg" ] && sed -n "/^\[group\.$rg\]/,/^\[/p" "$ssession" | grep -q "^tabs = [0-9]"; then echo "ok: the right sidebar's group of tabs is in the session with its tab"; else echo "FAILED: the sidebar group in the session ($rg)"; fail=1; fi
vault="$work/sidebar_edit"
printf '%s\n' 'wait 1500
move 1083 86
down 1083 86
up 1083 86
wait 800
move 955 316
down 955 316
up 955 316
wait 1500
quit' > "$work/sidebar_back.script"
unset EXHAUST_OPEN
EXHAUST_SCRIPT="$work/sidebar_back.script" $lim "$exe" "$vault" >"$work/sidebar_back.log" 2>&1
if [ -n "$rg" ] && sed -n "/^\[group\.$rg\]/,/^\[/p" "$ssession" | grep -q "^tabs = *$"; then echo "ok: after a restart the note was still in the sidebar and moved back to the main area"; else echo "FAILED: moving the note back to the main area"; fail=1; fi

# a reading view of a note shows an edit made in an editor of the same note elsewhere (5e): reading on the left, the same note editing on the right
run reading_refresh "wait 1200
move 751 50
down 751 50
up 751 50
wait 600
move 777 50
down 777 50
up 777 50
wait 600
move 790 80
down 790 80
up 790 80
wait 1200
shot $work/read_before.ppm
move 650 300
down 650 300
up 650 300
text  REFRESHED
wait 1500
shot $work/read_after.ppm
quit" Home.md
changed=$(python3 - "$work/read_before.ppm" "$work/read_after.ppm" <<'PY'
import sys
def load(path):
    d=open(path,'rb').read(); parts=d.split(b'\n',3); w,h=map(int,parts[1].split()); return w,h,parts[3]
try:
    w,h,a=load(sys.argv[1]); w2,h2,b=load(sys.argv[2])
    n=0
    for y in range(215,255):                       # the reading page on the left, where the text of the note is
        for x in range(320,540):
            i=(y*w+x)*3
            if a[i:i+3]!=b[i:i+3]: n+=1
    print(n)
except Exception:
    print(-1)
PY
)
if [ "${changed:--1}" -gt 30 ] 2>/dev/null; then echo "ok: the reading view showed the edit made in the editor of the same note ($changed pixels changed)"; else echo "FAILED: the reading view did not show the edit ($changed)"; fail=1; fi

# a table command from the slash menu (5f): with the caret in the last cell, "Table: Add row below" adds an empty row under it, and the typed text lands in it
vault="$work/table_slash"; rm -rf "$vault"; mkdir -p "$vault/.exhaust"
printf '[features]\nslash_commands = true\n[editor]\nlive_preview_blocks = false\n' > "$vault/.exhaust/settings.ini"   # a table is drawn as a picture in live preview since the blocks; this case is about the table commands in the text, which the unit test live_blocks covers for the drawn form
printf '# Tbl\n\n| Name | Qty |\n| :--- | --: |\n| a    | 1   |\n| bb   | 22  |\n\nafter\n' > "$vault/Table.md"
printf '%s\n' 'wait 1000
move 410 292
down 410 292
up 410 292
wait 300
text /
text tableaddrowbelow
wait 400
key enter
wait 600
text X
wait 2200
quit' > "$work/table_slash.script"
export EXHAUST_OPEN=Table.md
EXHAUST_SCRIPT="$work/table_slash.script" $lim "$exe" "$vault" >"$work/table_slash.log" 2>&1
unset EXHAUST_OPEN
if grep -qF '|      |    X |' "$vault/Table.md" && grep -qF '| bb   | 22  |' "$vault/Table.md" && grep -q '^after$' "$vault/Table.md" && ! grep -q '/table' "$vault/Table.md"; then echo "ok: the slash menu's Table: Add row below added a row and the typing went into it"; else echo "FAILED: table command from the slash menu"; cat "$vault/Table.md"; fail=1; fi

# a new note (Ctrl+N): "Untitled" is selected in the title, so the first words typed are its name; Enter makes the file and goes on to the text; a second note
# started the same way does not collide
vault="$work/new_note"; rm -rf "$vault"; mkdir -p "$vault/.exhaust"
printf '# x\n' > "$vault/Existing.md"
printf '%s\n' 'wait 1200
key mod+n
wait 800
text My Note
key enter
wait 600
text Body text here
wait 2500
quit' > "$work/new_note.script"
export EXHAUST_OPEN=Existing.md
EXHAUST_SCRIPT="$work/new_note.script" $lim "$exe" "$vault" >"$work/new_note.log" 2>&1
unset EXHAUST_OPEN
if [ -f "$vault/My Note.md" ] && [ "$(cat "$vault/My Note.md")" = "Body text here" ] && [ ! -e "$vault/Untitled.md" ] && [ ! -e "$vault/UntitledMy Note.md" ]; then echo "ok: a new note took its name from the first words typed and its text after Enter"; else echo "FAILED: new note ($(ls "$vault"); $(cat "$vault/My Note.md" 2>/dev/null))"; fail=1; fi

# a table drawn in live preview (the blocks): a click on a cell puts the caret in that cell and the table stays drawn (W5); typing goes into the cell; nothing else of the note changes
vault="$work/table_block"; rm -rf "$vault"; mkdir -p "$vault/.exhaust"
printf '# Tbl\n\n| Name | Qty |\n| :--- | --: |\n| a    | 1   |\n| bb   | 22  |\n\nafter\n' > "$vault/Table.md"
printf '%s\n' 'wait 1200
move 404 250
down 404 250
up 404 250
wait 300
text X
wait 2200
quit' > "$work/table_block.script"
export EXHAUST_OPEN=Table.md
EXHAUST_SCRIPT="$work/table_block.script" $lim "$exe" "$vault" >"$work/table_block.log" 2>&1
unset EXHAUST_OPEN
if grep -qxF '| a    | X1   |' "$vault/Table.md" && grep -qxF '| Name | Qty |' "$vault/Table.md" && grep -qxF '| bb   | 22  |' "$vault/Table.md" && grep -qxF 'after' "$vault/Table.md" && [ "$(wc -l < "$vault/Table.md")" -eq 8 ]; then echo "ok: a click on a cell of a table drawn in live preview put the caret in the cell and the typing went into it"; else echo "FAILED: click on a drawn table"; cat "$vault/Table.md"; fail=1; fi

# the same table, edited with the keys (W5): Tab and Enter move between the cells, and Enter in the last row adds a row
vault="$work/table_keys"; rm -rf "$vault"; mkdir -p "$vault/.exhaust"
printf '# Tbl\n\n| Name | Qty |\n| :--- | --: |\n| a    | 1   |\n| bb   | 22  |\n\nafter\n' > "$vault/Table.md"
printf '%s\n' 'wait 1200
move 350 258
down 350 258
up 350 258
wait 300
text Z
key tab
text Y
key enter
text W
key enter
text N
wait 2200
quit' > "$work/table_keys.script"
export EXHAUST_OPEN=Table.md
EXHAUST_SCRIPT="$work/table_keys.script" $lim "$exe" "$vault" >"$work/table_keys.log" 2>&1
unset EXHAUST_OPEN
if grep -qxF '| aZ    | 1Y   |' "$vault/Table.md" && grep -qxF '| bb   | 22W  |' "$vault/Table.md" && grep -q '^|  *|  *N *|$' "$vault/Table.md" && grep -qxF '| Name | Qty |' "$vault/Table.md" && grep -qxF 'after' "$vault/Table.md" && [ "$(wc -l < "$vault/Table.md")" -eq 9 ]; then echo "ok: Tab and Enter moved between the cells of a drawn table, and Enter in the last row added a row"; else echo "FAILED: table keys"; cat "$vault/Table.md"; fail=1; fi

# the default note to open (7a, [files] default_file): a chosen note opens at start instead of the last session; `empty` starts with no note; a note that is not there gives the empty tab
vault="$work/default_file"; rm -rf "$vault"; mkdir -p "$vault/.exhaust"
printf '# Welcome\n' > "$vault/Home.md"; printf 'Alpha\n' > "$vault/Alpha.md"
printf 'wait 600\nmove 21 604\ndown 21 604\nup 21 604\nwait 1500\nquit\n' > "$work/default_file.script"       # the click on the sidebar button changes the layout, so the session is saved
unset EXHAUST_OPEN
printf '[files]\ndefault_file = note\ndefault_file_note = Alpha.md\n' > "$vault/.exhaust/settings.ini"
EXHAUST_SCRIPT="$work/default_file.script" $lim "$exe" "$vault" >"$work/default_file.log" 2>&1
dsession=$(find "$work" -name session.ini -newer "$work/default_file.script" | head -1)
if [ -n "$dsession" ] && grep -q "Alpha.md" "$dsession"; then echo "ok: default_file = note opens the chosen note at start"; else echo "FAILED: default_file = note"; fail=1; fi
printf '[files]\ndefault_file = empty\n' > "$vault/.exhaust/settings.ini"
export EXHAUST_OPEN=Home.md
EXHAUST_SCRIPT="$work/default_file.script" $lim "$exe" "$vault" >"$work/default_file2.log" 2>&1
unset EXHAUST_OPEN
grep -q "Home.md" "$dsession" || { echo "FAILED: the earlier session did not hold Home.md (the check below means nothing)"; fail=1; }
EXHAUST_SCRIPT="$work/default_file.script" $lim "$exe" "$vault" >"$work/default_file3.log" 2>&1
if ! grep -q "Home.md" "$dsession" && ! grep -q "Alpha.md" "$dsession"; then echo "ok: default_file = empty starts without the last session's notes"; else echo "FAILED: default_file = empty"; fail=1; fi

# hotkeys (7c): the default shortcut of Open settings (Ctrl+,) opens the settings tab; with a hotkeys.ini that gives the command another shortcut
# the old one does nothing and the new one works; the Hotkeys page's file is the one the program reads
vault="$work/hotkeys_run"; rm -rf "$vault"; mkdir -p "$vault/.exhaust"
printf '# Welcome\n' > "$vault/Home.md"
printf 'wait 600\nkey mod+comma\nwait 600\nmove 21 604\ndown 21 604\nup 21 604\nwait 1500\nquit\n' > "$work/hk_default.script"
printf 'wait 600\nkey mod+comma\nwait 300\nkey ctrl+alt+j\nwait 600\nmove 21 604\ndown 21 604\nup 21 604\nwait 1500\nquit\n' > "$work/hk_custom.script"
export EXHAUST_OPEN=Home.md
EXHAUST_SCRIPT="$work/hk_default.script" $lim "$exe" "$vault" >"$work/hk_default.log" 2>&1
hsession=$(find "$work" -name session.ini -newer "$work/hk_default.script" | head -1)
if [ -n "$hsession" ] && grep -q "view = settings" "$hsession"; then echo "ok: Ctrl+, opens the settings (the default shortcut)"; else echo "FAILED: the default shortcut Ctrl+,"; fail=1; fi
reset_state
printf '[hotkeys]\napp.open-settings = Ctrl+Alt+J\n' > "$vault/.exhaust/hotkeys.ini"
printf 'wait 600\nkey mod+comma\nwait 600\nmove 21 604\ndown 21 604\nup 21 604\nwait 1500\nquit\n' > "$work/hk_old.script"
EXHAUST_SCRIPT="$work/hk_old.script" $lim "$exe" "$vault" >"$work/hk_old.log" 2>&1
hsession=$(find "$work" -name session.ini -newer "$work/hk_old.script" | head -1)
if [ -n "$hsession" ] && ! grep -q "view = settings" "$hsession"; then echo "ok: a shortcut that was taken away does nothing"; else echo "FAILED: the old shortcut still works"; fail=1; fi
reset_state
EXHAUST_SCRIPT="$work/hk_custom.script" $lim "$exe" "$vault" >"$work/hk_custom.log" 2>&1
hsession=$(find "$work" -name session.ini -newer "$work/hk_custom.script" | head -1)
if [ -n "$hsession" ] && grep -q "view = settings" "$hsession"; then echo "ok: the shortcut from hotkeys.ini opens the settings"; else echo "FAILED: the shortcut from hotkeys.ini"; fail=1; fi
unset EXHAUST_OPEN

# file recovery (7e): the first save of a note keeps the text it had on disk; the history lists it, shows the changes, and Restore puts it back
# as an edit of the note (which the autosave then writes), after keeping the text that was there as one more snapshot
vault="$work/history_run"; rm -rf "$vault"; mkdir -p "$vault/.exhaust"
printf '# Welcome\n\nHello.\n' > "$vault/Home.md"
printf '[hotkeys]\nfile-recovery.open-local-history = Ctrl+Alt+H\n' > "$vault/.exhaust/hotkeys.ini"
printf 'wait 800\nmove 420 250\ndown 420 250\nup 420 250\nwait 200\ntext  typed more\nwait 2500\nquit\n' > "$work/hist_type.script"
printf 'wait 800\nkey ctrl+alt+h\nwait 800\nkey enter\nwait 1200\nmove 560 20\ndown 560 20\nup 560 20\nwait 2500\nquit\n' > "$work/hist_restore.script"
reset_state
export EXHAUST_OPEN=Home.md
EXHAUST_SCRIPT="$work/hist_type.script" $lim "$exe" "$vault" >"$work/hist_type.log" 2>&1
hfirst=$(find "$work" -name 'Home.md.*.snap' | head -1)
if grep -q "typed more" "$vault/Home.md" && [ -n "$hfirst" ] && [ "$(cat "$hfirst")" = "$(printf '# Welcome\n\nHello.')" ]; then echo "ok: the first save kept the text the note had before"; else echo "FAILED: no snapshot of the text before the first save"; fail=1; fi
EXHAUST_SCRIPT="$work/hist_restore.script" $lim "$exe" "$vault" >"$work/hist_restore.log" 2>&1
if [ "$(cat "$vault/Home.md")" = "$(printf '# Welcome\n\nHello.')" ]; then echo "ok: Restore put the earlier version back"; else echo "FAILED: Restore did not put the earlier version back"; fail=1; fi
if [ -n "$(find "$work" -name 'Home.md.*.snap' -exec grep -l "typed more" {} + 2>/dev/null)" ]; then echo "ok: the text that was replaced is in the history"; else echo "FAILED: the text a restore replaced was not kept"; fail=1; fi
unset EXHAUST_OPEN

# workspaces (7e): a layout saved under a name comes back after the tabs changed, and it is in workspaces.ini
vault="$work/layout_run"; rm -rf "$vault"; mkdir -p "$vault/.exhaust"
printf '# Welcome\n' > "$vault/Home.md"
printf '[features]\nworkspaces = true\n' > "$vault/.exhaust/settings.ini"
printf '[hotkeys]\nworkspaces.save-workspace-layout = Ctrl+Alt+W\nworkspaces.load-workspace-layout = Ctrl+Alt+L\n' > "$vault/.exhaust/hotkeys.ini"
printf 'wait 800\nkey ctrl+alt+w\nwait 500\ntext Writing\nwait 200\nkey enter\nwait 600\nmove 405 15\ndown 405 15\nup 405 15\nwait 500\nkey ctrl+alt+l\nwait 500\nkey enter\nwait 800\nmove 21 604\ndown 21 604\nup 21 604\nwait 1500\nquit\n' > "$work/layout.script"
printf 'wait 800\nmove 405 15\ndown 405 15\nup 405 15\nwait 500\nmove 21 604\ndown 21 604\nup 21 604\nwait 1500\nquit\n' > "$work/layout_control.script"
reset_state       # only this vault has a session folder, so the one find picks is the right one
export EXHAUST_OPEN=Home.md
EXHAUST_SCRIPT="$work/layout_control.script" $lim "$exe" "$vault" >"$work/layout_control.log" 2>&1
lsession=$(find "$work" -name session.ini | head -1)
lcontrol=$(grep -c '^\[tab\.' "$lsession" 2>/dev/null)
reset_state
EXHAUST_SCRIPT="$work/layout.script" $lim "$exe" "$vault" >"$work/layout.log" 2>&1
lsession=$(find "$work" -name session.ini | head -1)
ltabs=$(grep -c '^\[tab\.' "$lsession" 2>/dev/null)
if [ "$lcontrol" = "2" ] && [ "$ltabs" = "1" ]; then echo "ok: loading a saved layout brought back its one tab"; else echo "FAILED: loading a saved layout (tabs without a load: $lcontrol, with one: $ltabs)"; fail=1; fi
if grep -q '^\[workspace.Writing\]' "$vault/.exhaust/workspaces.ini" 2>/dev/null; then echo "ok: the layout is in workspaces.ini"; else echo "FAILED: workspaces.ini has no layout"; fail=1; fi
reset_state
unset EXHAUST_OPEN

# themes (7d): the theme file named in the settings colours the window, and a change to the file shows without a restart
vault="$work/theme_live"; rm -rf "$vault"; mkdir -p "$vault/.exhaust/themes"
printf '# Welcome\n' > "$vault/Home.md"
printf '[appearance]\ntheme = Rose\n' > "$vault/.exhaust/settings.ini"
printf '[theme]\nname = Rose\nbase = light\n[colors]\nbackground = #ffe0e6\n' > "$vault/.exhaust/themes/rose.theme"
printf 'wait 1500\nshot %s\nwait 2200\nshot %s\nquit\n' "$work/theme_a.ppm" "$work/theme_b.ppm" > "$work/theme_live.script"
( n=0; until [ -s "$work/theme_a.ppm" ] || [ $n -ge 100 ]; do sleep 0.1; n=$((n+1)); done; sleep 0.4; printf '[theme]\nname = Rose\nbase = light\n[colors]\nbackground = #e0ffe6\n' > "$vault/.exhaust/themes/rose.theme.tmp" && mv "$vault/.exhaust/themes/rose.theme.tmp" "$vault/.exhaust/themes/rose.theme" ) &
export EXHAUST_OPEN=Home.md
EXHAUST_SCRIPT="$work/theme_live.script" $lim "$exe" "$vault" >"$work/theme_live.log" 2>&1
unset EXHAUST_OPEN
wait
tcolors=$(python3 - "$work/theme_a.ppm" "$work/theme_b.ppm" <<'PY'
import sys
def px(path, x, y):
    d=open(path,'rb').read(); parts=d.split(b'\n',3); w,h=map(int,parts[1].split()); i=(y*w+x)*3; return tuple(parts[3][i:i+3])
try:
    print(px(sys.argv[1],600,500), px(sys.argv[2],600,500))
except Exception:
    print("none")
PY
)
if [ "$tcolors" = "(255, 224, 230) (224, 255, 230)" ]; then echo "ok: a theme file colours the window and a change to it shows within a second or two"; else echo "FAILED: the theme file's colours ($tcolors)"; fail=1; fi

# fonts (W7): font_text names the font of notes and a note is drawn in it at once (twenty i's are wider in the monospace family); Ctrl and the wheel over a note change
# font_size by one for each notch, write it to settings.ini and draw the note larger; at the limit the size stays; with quick_font_size off the wheel does nothing
fontink() {   # file: the rightmost column (x 300 to 790, y 100 to 420) with a pixel that differs from the empty background of the editor
python3 - "$1" <<'PY'
import sys
d=open(sys.argv[1],'rb').read(); parts=d.split(b'\n',3); w,h=map(int,parts[1].split()); px=parts[3]
def at(x,yy): i=(yy*w+x)*3; return px[i:i+3]
bg=at(500,650); best=-1
for x in range(300,min(w-300,790)):
    for yy in range(100,420):
        if at(x,yy)!=bg: best=x; break
print(best)
PY
}
vault="$work/font_run"; rm -rf "$vault"; mkdir -p "$vault/.exhaust"
printf '# Welcome\n\niiiiiiiiiiiiiiiiiiii iiiiiiiiiiiiiiiiiiii\n' > "$vault/Home.md"
reset_state
export EXHAUST_OPEN=Home.md
printf 'wait 1200\nshot %s\nquit\n' "$work/font_base.ppm" > "$work/font_base.script"
EXHAUST_SCRIPT="$work/font_base.script" $lim "$exe" "$vault" >"$work/font_base.log" 2>&1
printf '[appearance]\nfont_text = Atkinson Hyperlegible Mono\n' > "$vault/.exhaust/settings.ini"
reset_state
printf 'wait 1200\nshot %s\nquit\n' "$work/font_mono.ppm" > "$work/font_mono.script"
EXHAUST_SCRIPT="$work/font_mono.script" $lim "$exe" "$vault" >"$work/font_mono.log" 2>&1
font_base=$(fontink "$work/font_base.ppm"); font_mono=$(fontink "$work/font_mono.ppm")
if [ "$font_mono" -gt "$((font_base + 40))" ] 2>/dev/null; then echo "ok: font_text = the monospace family draws a note in it (the text reaches x $font_base, then $font_mono)"; else echo "FAILED: the text font setting (text reaches x $font_base with the default, $font_mono with the monospace family)"; fail=1; fi
rm -f "$vault/.exhaust/settings.ini"; reset_state
printf 'wait 1200\nctrlwheel 500 300 1\nwait 150\nctrlwheel 500 300 1\nwait 150\nctrlwheel 500 300 1\nwait 150\nctrlwheel 500 300 1\nwait 150\nctrlwheel 500 300 1\nwait 150\nctrlwheel 500 300 1\nwait 150\nctrlwheel 500 300 1\nwait 150\nctrlwheel 500 300 1\nwait 600\nshot %s\nquit\n' "$work/font_wheel.ppm" > "$work/font_wheel.script"
EXHAUST_SCRIPT="$work/font_wheel.script" $lim "$exe" "$vault" >"$work/font_wheel.log" 2>&1
font_wheel=$(fontink "$work/font_wheel.ppm")
if grep -q "font_size = 24" "$vault/.exhaust/settings.ini" 2>/dev/null && [ "$font_wheel" -gt "$((font_base + 25))" ] 2>/dev/null; then echo "ok: Ctrl and the wheel over a note, eight notches up, made the text 24 points, written to settings.ini and drawn (the text reaches x $font_base, then $font_wheel)"; else echo "FAILED: Ctrl and the wheel (file: $(grep font_size "$vault/.exhaust/settings.ini" 2>/dev/null), text reaches x $font_base, then $font_wheel)"; fail=1; fi
printf '[appearance]\nfont_size = 9\n' > "$vault/.exhaust/settings.ini"; reset_state
printf 'wait 1200\nctrlwheel 500 300 -1\nwait 150\nctrlwheel 500 300 -1\nwait 150\nctrlwheel 500 300 -1\nwait 600\nquit\n' > "$work/font_down.script"
EXHAUST_SCRIPT="$work/font_down.script" $lim "$exe" "$vault" >"$work/font_down.log" 2>&1
if grep -q "font_size = 8" "$vault/.exhaust/settings.ini" 2>/dev/null; then echo "ok: three notches down from 9 points stop at 8"; else echo "FAILED: the smallest font size (file: $(grep font_size "$vault/.exhaust/settings.ini" 2>/dev/null))"; fail=1; fi
printf '[appearance]\nquick_font_size = false\n' > "$vault/.exhaust/settings.ini"; reset_state
printf 'wait 1200\nctrlwheel 500 300 1\nwait 150\nctrlwheel 500 300 1\nwait 600\nquit\n' > "$work/font_off.script"
EXHAUST_SCRIPT="$work/font_off.script" $lim "$exe" "$vault" >"$work/font_off.log" 2>&1
if ! grep -q "^font_size" "$vault/.exhaust/settings.ini" 2>/dev/null; then echo "ok: with quick_font_size off the wheel leaves the font size alone"; else echo "FAILED: quick_font_size off (file: $(grep "^font_size" "$vault/.exhaust/settings.ini" 2>/dev/null))"; fail=1; fi

# the shell (7f): zoom from the keyboard is written to settings.ini and changes the window at once; show_ribbon and ribbon_items hide the ribbon or some of
# its buttons; high_contrast = on gives the high contrast colours whatever theme is named; window_width and window_height give the size of the window
shellpx() {   # file x y: the pixel as "r,g,b" and the size of the picture as "WxH" when x is -1
python3 - "$1" "$2" "$3" <<'PY'
import sys
d=open(sys.argv[1],'rb').read(); parts=d.split(b'\n',3); w,h=map(int,parts[1].split()); x=int(sys.argv[2]); y=int(sys.argv[3])
if x < 0: print("%dx%d" % (w,h))
else:
    i=(y*w+x)*3; print("%d,%d,%d" % tuple(parts[3][i:i+3]))
PY
}
shellrow() {  # file y: the first x (from 3) whose pixel differs from the one at x=2, and, with a band, how many pixels in x 5..40 and y 10..130 differ from the background
python3 - "$1" "$2" <<'PY'
import sys
d=open(sys.argv[1],'rb').read(); parts=d.split(b'\n',3); w,h=map(int,parts[1].split()); y=int(sys.argv[2]); px=parts[3]
def at(x,yy): i=(yy*w+x)*3; return px[i:i+3]
bg=at(2,y); first=-1
for x in range(3,w):
    if at(x,y)!=bg: first=x; break
bg2=at(2,300); top=sum(1 for yy in range(10,130) for x in range(5,40) if at(x,yy)!=bg2); bottom=sum(1 for yy in range(680,720) for x in range(5,40) if at(x,yy)!=bg2)
print(first, top, bottom)
PY
}
vault="$work/shell_run"; rm -rf "$vault"; mkdir -p "$vault/.exhaust/themes"
printf '# Welcome\n' > "$vault/Home.md"
printf '[theme]\nname = Rose\nbase = light\n[colors]\nbackground = #ffe0e6\n' > "$vault/.exhaust/themes/rose.theme"
reset_state
export EXHAUST_OPEN=Home.md
printf 'wait 1200\nshot %s\nquit\n' "$work/shell_base.ppm" > "$work/shell_base.script"
EXHAUST_SCRIPT="$work/shell_base.script" $lim "$exe" "$vault" >"$work/shell_base.log" 2>&1
printf 'wait 800\nkey mod+=\nwait 300\nkey mod+=\nwait 1200\nshot %s\nquit\n' "$work/shell_zoom.ppm" > "$work/shell_zoom.script"
EXHAUST_SCRIPT="$work/shell_zoom.script" $lim "$exe" "$vault" >"$work/shell_zoom.log" 2>&1
set -- $(shellrow "$work/shell_base.ppm" 300); base_first=$1; base_top=$2; base_bottom=$3
set -- $(shellrow "$work/shell_zoom.ppm" 300); zoom_first=$1
if grep -q "zoom_percent = 125" "$vault/.exhaust/settings.ini" 2>/dev/null && [ "$zoom_first" -gt "$((base_first + 5))" ] 2>/dev/null; then echo "ok: Ctrl+= twice zoomed to 125 percent, written to settings.ini and drawn (ribbon edge at $base_first, then $zoom_first)"; else echo "FAILED: zoom from the keyboard (file: $(grep zoom "$vault/.exhaust/settings.ini" 2>/dev/null), ribbon edge $base_first then $zoom_first)"; fail=1; fi
rm -f "$vault/.exhaust/settings.ini"
printf '[interface]\nshow_ribbon = false\n' > "$vault/.exhaust/settings.ini"
EXHAUST_SCRIPT="$work/shell_base.script" $lim "$exe" "$vault" >"$work/shell_noribbon.log" 2>&1
set -- $(shellrow "$work/shell_base.ppm" 300); nr_first=$1
if [ "$nr_first" -gt 150 ] 2>/dev/null && [ "$base_first" -lt 60 ]; then echo "ok: show_ribbon = false hides the ribbon (the first edge moved from $base_first to $nr_first)"; else echo "FAILED: show_ribbon = false (edge $base_first, then $nr_first)"; fail=1; fi
printf '[interface]\nribbon_items = app.open-settings\n' > "$vault/.exhaust/settings.ini"
EXHAUST_SCRIPT="$work/shell_base.script" $lim "$exe" "$vault" >"$work/shell_items.log" 2>&1
set -- $(shellrow "$work/shell_base.ppm" 300); it_first=$1; it_top=$2; it_bottom=$3
if [ "$base_top" -gt 100 ] && [ "$it_top" -lt 5 ] && [ "$it_bottom" -gt 20 ] 2>/dev/null; then echo "ok: ribbon_items = app.open-settings keeps the settings button and drops the others ($base_top then $it_top pixels at the top, $it_bottom at the bottom)"; else echo "FAILED: ribbon_items (top $base_top then $it_top, bottom $it_bottom)"; fail=1; fi
printf '[appearance]\nhigh_contrast = on\ncolor_scheme = dark\ntheme = Rose\n' > "$vault/.exhaust/settings.ini"
printf 'wait 1500\nshot %s\nquit\n' "$work/shell_hc.ppm" > "$work/shell_hc.script"
EXHAUST_SCRIPT="$work/shell_hc.script" $lim "$exe" "$vault" >"$work/shell_hc.log" 2>&1
hcpx=$(shellpx "$work/shell_hc.ppm" 600 500)
printf '[appearance]\ncolor_scheme = dark\ntheme = Rose\n' > "$vault/.exhaust/settings.ini"
EXHAUST_SCRIPT="$work/shell_hc.script" $lim "$exe" "$vault" >"$work/shell_nohc.log" 2>&1
nohcpx=$(shellpx "$work/shell_hc.ppm" 600 500)
if [ "$hcpx" = "0,0,0" ] && [ "$nohcpx" = "255,224,230" ]; then echo "ok: high_contrast = on gives the high contrast colours and not the named theme's ($hcpx; without it $nohcpx)"; else echo "FAILED: high contrast ($hcpx, without it $nohcpx)"; fail=1; fi
printf '[appearance]\nwindow_width = 900\nwindow_height = 600\n' > "$vault/.exhaust/settings.ini"
reset_state   # a vault with no session: since 2026-12-11 the session gives back the main window's last size (ISSUES 52), so this case starts without one
EXHAUST_SCRIPT="$work/shell_base.script" $lim "$exe" "$vault" >"$work/shell_size.log" 2>&1
szpx=$(shellpx "$work/shell_base.ppm" -1 0)
if [ "$szpx" = "900x600" ]; then echo "ok: window_width and window_height give the size of the window"; else echo "FAILED: the window size ($szpx)"; fail=1; fi
unset EXHAUST_OPEN
reset_state

# the canvas (6a): a .canvas file opens as a board; a double click on empty space makes a text card, typing fills it, Escape ends the edit, and the autosave writes
# the file with the new card and every key the file had; a new canvas from the command palette is written when something is added; the view is kept in the session
canvas_vault() {   # name: a vault with Board.canvas (one card, a key Exhaust does not know) and a note
    vault="$work/$1"; rm -rf "$vault"; mkdir -p "$vault"
    printf '# Welcome\n' > "$vault/Home.md"
    printf '{\n\t"nodes":[\n\t\t{"id":"a1","type":"text","text":"First","x":-100,"y":-40,"width":250,"height":80,"zIndex":3}\n\t],\n\t"edges":[],\n\t"meta":{"keep":[1,2.50]}\n}' > "$vault/Board.canvas"
}
reset_state
canvas_vault canvas_edit
printf 'wait 1500\nmove 400 160\ndown 400 160\nup 400 160\nmove 400 160\ndown 400 160\nup 400 160\nwait 400\ntext Hello canvas\nwait 300\nkey escape\nwait 2200\nquit\n' > "$work/canvas_edit.script"
EXHAUST_OPEN=Board.canvas EXHAUST_SCRIPT="$work/canvas_edit.script" $lim "$exe" "$vault" >"$work/canvas_edit.log" 2>&1
if grep -q '"text":"Hello canvas"' "$vault/Board.canvas" && grep -q '"zIndex":3' "$vault/Board.canvas" && grep -q '"meta":{"keep":\[1,2.50\]}' "$vault/Board.canvas" && grep -q '"text":"First"' "$vault/Board.canvas"; then echo "ok: a double click made a text card, the text typed in it was saved, and the keys the file had were kept"; else echo "FAILED: the canvas edit ($(cat "$vault/Board.canvas" | tr '\n\t' '  '))"; fail=1; fi
# the view was written to the session
if [ -n "$(find "$work" -name session.ini -newer "$work/canvas_edit.script" -exec grep -l 'view\.Board\.canvas' {} + 2>/dev/null)" ]; then echo "ok: the view of the canvas is in the session"; else echo "FAILED: the view of the canvas is not in the session"; fail=1; fi
# a canvas that is not valid JSON is never changed, whatever is done in it
reset_state
canvas_vault canvas_broken
printf '{"nodes": [ not json' > "$vault/Board.canvas"
printf 'wait 1500\nmove 400 160\ndown 400 160\nup 400 160\nmove 400 160\ndown 400 160\nup 400 160\nwait 300\ntext x\nkey delete\nkey mod+a\nwait 2200\nquit\n' > "$work/canvas_broken.script"
EXHAUST_OPEN=Board.canvas EXHAUST_SCRIPT="$work/canvas_broken.script" $lim "$exe" "$vault" >"$work/canvas_broken.log" 2>&1
if [ "$(cat "$vault/Board.canvas")" = '{"nodes": [ not json' ]; then echo "ok: a canvas that is not JSON is left as it was"; else echo "FAILED: a broken canvas was changed ($(cat "$vault/Board.canvas"))"; fail=1; fi
# a new canvas from the command palette: nothing is written until something is added
reset_state
canvas_vault canvas_new
printf 'wait 1200\nkey mod+p\nwait 400\ntext create new canvas\nwait 400\nkey enter\nwait 1200\nmove 400 160\ndown 400 160\nup 400 160\nmove 400 160\ndown 400 160\nup 400 160\nwait 400\ntext Brand new\nwait 300\nkey escape\nwait 2200\nquit\n' > "$work/canvas_new.script"
EXHAUST_OPEN=Home.md EXHAUST_SCRIPT="$work/canvas_new.script" $lim "$exe" "$vault" >"$work/canvas_new.log" 2>&1
if [ -f "$vault/Untitled.canvas" ] && grep -q '"text":"Brand new"' "$vault/Untitled.canvas" && grep -q '"edges":\[\]' "$vault/Untitled.canvas"; then echo "ok: Create new canvas made Untitled.canvas, written when the first card was added"; else echo "FAILED: the new canvas ($(ls "$vault"); $(cat "$vault/Untitled.canvas" 2>/dev/null | tr '\n\t' '  '))"; fail=1; fi
reset_state

# bases (6b-iii): a .base file opens as a table and is never rewritten by opening it (comments, unknown keys and odd spacing stay byte for byte); Create new base
# from the command palette makes Untitled.base with one table view; a base block in a note is shown in reading mode without changing the note
bases_vault() {   # name: a vault with Notes.base (a comment, an unknown key) and a few notes with properties
    vault="$work/$1"; rm -rf "$vault"; mkdir -p "$vault"
    printf -- '---\nstatus: Done\nprice: 3\n---\n# One\n' > "$vault/One.md"
    printf -- '---\nstatus: Planned\nprice: 4\n---\n# Two\n' > "$vault/Two.md"
    printf '# a comment\nfilters:   file.ext == "md"\nviews:\n  - {type: table, name: "All  notes", order: [file.name, status, price]}\nkeep: [1,   2]\n' > "$vault/Notes.base"
    printf 'Text\n\n```base\nviews:\n  - type: list\n    order: [file.name]\n```\n' > "$vault/Embed.md"
}
reset_state
bases_vault bases_open
cp "$vault/Notes.base" "$work/bases_open.orig"; cp "$vault/Embed.md" "$work/bases_embed.orig"
printf 'wait 2500\nmove 400 160\nwheel 400 300 -3\nwait 500\nquit\n' > "$work/bases_open.script"
EXHAUST_OPEN=Notes.base EXHAUST_SCRIPT="$work/bases_open.script" $lim "$exe" "$vault" >"$work/bases_open.log" 2>&1
if cmp -s "$vault/Notes.base" "$work/bases_open.orig"; then echo "ok: a base that was only opened and scrolled is byte for byte as it was"; else echo "FAILED: opening a base changed it ($(cat "$vault/Notes.base"))"; fail=1; fi
reset_state
bases_vault bases_embed
printf 'wait 2500\nquit\n' > "$work/bases_embed.script"
EXHAUST_OPEN=Embed.md EXHAUST_SCRIPT="$work/bases_embed.script" $lim "$exe" "$vault" >"$work/bases_embed.log" 2>&1
if cmp -s "$vault/Embed.md" "$work/bases_embed.orig"; then echo "ok: a note with a base block is not changed by showing it"; else echo "FAILED: a note with a base block was changed"; fail=1; fi
reset_state
bases_vault bases_new
printf 'wait 1200\nkey mod+p\nwait 400\ntext create new base\nwait 400\nkey enter\nwait 1500\nquit\n' > "$work/bases_new.script"
EXHAUST_OPEN=One.md EXHAUST_SCRIPT="$work/bases_new.script" $lim "$exe" "$vault" >"$work/bases_new.log" 2>&1
if [ -f "$vault/Untitled.base" ] && grep -q 'type: table' "$vault/Untitled.base"; then echo "ok: Create new base made Untitled.base with a table view"; else echo "FAILED: the new base ($(ls "$vault"); $(cat "$vault/Untitled.base" 2>/dev/null | tr '\n' ' '))"; fail=1; fi
reset_state

# pictures (6c-i): a picture file opens in a tab of its own, is read and decoded on the service thread and is never changed; a file that is not a picture
# shows a message and the program goes on
images_dir=$(dirname "$0")/data/images
reset_state
vault="$work/images_open"; rm -rf "$vault"; mkdir -p "$vault"
printf '# Welcome\n' > "$vault/Home.md"
cp "$images_dir/pattern.png" "$vault/pic.png"; cp "$images_dir/pattern.avif" "$vault/pic.avif"; cp "$images_dir/shapes.svg" "$vault/logo.svg"
head -c 3000 /dev/urandom > "$vault/broken.png" 2>/dev/null || printf 'not a picture at all' > "$vault/broken.png"
cp "$vault/pic.png" "$work/pic.orig"; cp "$vault/broken.png" "$work/broken.orig"
printf 'wait 1500\nwheel 600 300 -2\nwait 800\nquit\n' > "$work/images_open.script"
for f in pic.png pic.avif logo.svg broken.png; do
    EXHAUST_OPEN=$f EXHAUST_SCRIPT="$work/images_open.script" $lim "$exe" "$vault" >"$work/images_open.log" 2>&1
    rc=$?
    if [ $rc -eq 0 ]; then echo "ok: $f opened in a tab and the program ended normally"; else echo "FAILED: opening $f ended with status $rc"; fail=1; fi
done
if cmp -s "$vault/pic.png" "$work/pic.orig" && cmp -s "$vault/broken.png" "$work/broken.orig"; then echo "ok: opening pictures does not change them"; else echo "FAILED: a picture file was changed by opening it"; fail=1; fi
if [ -n "$(find "$work" -name session.ini -exec grep -l 'image' {} + 2>/dev/null)" ]; then echo "ok: the picture tab is in the session"; else echo "FAILED: the picture tab is not in the session"; fail=1; fi
reset_state

# audio (6c-ii): an audio file opens in a tab, loads on the service thread, plays with Space on the dummy output driver and is never changed; a format the
# built-in decoders do not take says so
audio_dir=$(dirname "$0")/data/audio
reset_state
vault="$work/audio_open"; rm -rf "$vault"; mkdir -p "$vault"
printf '# Welcome\n' > "$vault/Home.md"
cp "$audio_dir/tone.flac" "$vault/a.flac"; cp "$audio_dir/tone.mp3" "$vault/a.mp3"; cp "$audio_dir/tone.ogg" "$vault/a.ogg"; cp "$audio_dir/tone16.wav" "$vault/a.wav"; printf 'not really audio' > "$vault/a.m4a"
cp "$vault/a.flac" "$work/a.flac.orig"
printf 'wait 1500\nkey space\nwait 500\nkey space\nwait 300\nquit\n' > "$work/audio_open.script"
for f in a.flac a.mp3 a.ogg a.wav a.m4a; do
    SDL_AUDIODRIVER=dummy EXHAUST_OPEN=$f EXHAUST_SCRIPT="$work/audio_open.script" $lim "$exe" "$vault" >"$work/audio_open.log" 2>&1
    rc=$?
    if [ $rc -eq 0 ]; then echo "ok: $f opened in a tab, was played and paused, and the program ended normally"; else echo "FAILED: opening $f ended with status $rc"; fail=1; fi
done
if cmp -s "$vault/a.flac" "$work/a.flac.orig"; then echo "ok: playing an audio file does not change it"; else echo "FAILED: an audio file was changed"; fail=1; fi
reset_state

# dropping a file into a note (formats.md, "Dropping files into a note"): the file from outside is copied into the vault, never replacing one, and a link is
# written in the note where it was dropped; with the attachment folder set the copy goes there; the dropped file is only read
reset_state
mkdir -p "$work/dropsrc"
printf 'PNGDATA-1234567890' > "$work/dropsrc/pic.png"; printf 'plain' > "$work/dropsrc/readme.txt"
run drop_attach "wait 1000
drop $work/dropsrc/pic.png 780 650
wait 1500
drop $work/dropsrc/pic.png 780 650
wait 1500
drop $work/dropsrc/readme.txt 780 650
wait 3000
quit" Home.md
if cmp -s "$work/dropsrc/pic.png" "$work/drop_attach/pic.png" && cmp -s "$work/dropsrc/pic.png" "$work/drop_attach/pic 2.png" && [ -e "$work/drop_attach/readme.txt" ]; then echo "ok: dropped files are copied into the vault and never replace each other"; else echo "FAILED: the dropped files were not copied (see $work/drop_attach.log)"; fail=1; fi
if grep -q '!\[\[pic.png\]\]' "$work/drop_attach/Home.md" && grep -q '!\[\[pic 2.png\]\]' "$work/drop_attach/Home.md" && grep -q '\[\[readme.txt\]\]' "$work/drop_attach/Home.md" && grep -q '^# Welcome' "$work/drop_attach/Home.md" && grep -q 'Hello\.' "$work/drop_attach/Home.md"; then echo "ok: the links are in the note and the rest of the note is as it was"; else echo "FAILED: the links are not in the note: $(cat "$work/drop_attach/Home.md")"; fail=1; fi
if [ "$(cat "$work/dropsrc/pic.png")" = "PNGDATA-1234567890" ]; then echo "ok: the dropped file itself is untouched"; else echo "FAILED: the dropped file was changed"; fail=1; fi
reset_state
run drop_folder "wait 100
quit" Home.md
vault="$work/drop_folder"
mkdir -p "$vault/.exhaust"
printf '[files]\nattachment_location = folder\nattachment_folder = Files/Pics\n' > "$vault/.exhaust/settings.ini"
printf 'wait 1000\ndrop %s/dropsrc/pic.png 500 300\nwait 3500\nquit\n' "$work" > "$work/drop_folder2.script"
rm -f "$vault/pic.png"
EXHAUST_OPEN=Home.md EXHAUST_SCRIPT="$work/drop_folder2.script" $lim "$exe" "$vault" >"$work/drop_folder2.log" 2>&1
if cmp -s "$work/dropsrc/pic.png" "$vault/Files/Pics/pic.png" && grep -q '!\[\[pic.png\]\]' "$vault/Home.md"; then echo "ok: with an attachment folder the copy goes there and the link, written as link_format shortest says, names it by its name"; else echo "FAILED: the attachment folder was not used: $(cat "$vault/Home.md")"; fail=1; fi
reset_state

# links the way you ask (W8, formats.md "Links the way you ask (W8)"): link_format absolute writes the path from the vault, use_wikilinks off writes Markdown links, the command
# Insert attachment copies a chosen file and links it at the caret, a click follows a Markdown link to a note in another folder, and always_focus_new_tabs off opens a linked
# note behind the one you are in
vault="$work/drop_absolute"; rm -rf "$vault"; mkdir -p "$vault/.exhaust"
printf '# Welcome\n\nHello.\n' > "$vault/Home.md"
printf '[files]\nattachment_location = folder\nattachment_folder = Files/Pics\nlink_format = absolute\n' > "$vault/.exhaust/settings.ini"
reset_state
printf 'wait 1000\ndrop %s/dropsrc/pic.png 500 300\nwait 3500\nquit\n' "$work" > "$work/drop_abs.script"
EXHAUST_OPEN=Home.md EXHAUST_SCRIPT="$work/drop_abs.script" $lim "$exe" "$vault" >"$work/drop_abs.log" 2>&1
if cmp -s "$work/dropsrc/pic.png" "$vault/Files/Pics/pic.png" && grep -q '!\[\[Files/Pics/pic.png\]\]' "$vault/Home.md"; then echo "ok: link_format absolute writes the path from the vault"; else echo "FAILED: link_format absolute: $(cat "$vault/Home.md")"; fail=1; fi
vault="$work/drop_md"; rm -rf "$vault"; mkdir -p "$vault/.exhaust"
printf '# Welcome\n\nHello.\n' > "$vault/Home.md"
printf '[files]\nuse_wikilinks = false\n' > "$vault/.exhaust/settings.ini"
reset_state
printf 'wait 1000\ndrop %s/dropsrc/pic.png 500 300\nwait 1500\ndrop %s/dropsrc/readme.txt 500 300\nwait 3000\nquit\n' "$work" "$work" > "$work/drop_md.script"
EXHAUST_OPEN=Home.md EXHAUST_SCRIPT="$work/drop_md.script" $lim "$exe" "$vault" >"$work/drop_md.log" 2>&1
if grep -q '!\[\](pic.png)' "$vault/Home.md" && grep -q '\[readme.txt\](readme.txt)' "$vault/Home.md" && ! grep -q '\[\[' "$vault/Home.md"; then echo "ok: use_wikilinks off writes Markdown links for a dropped picture and file"; else echo "FAILED: use_wikilinks off: $(cat "$vault/Home.md")"; fail=1; fi
# a heading of the note you are in, chosen from the [[ list with use_wikilinks off, is a Markdown link to it: [Second part](#Second%20part) (ISSUES 119 i)
vault="$work/self_md"; rm -rf "$vault"; mkdir -p "$vault/.exhaust"
printf '# Second part\n\nText.\n' > "$vault/Home.md"
printf '[files]\nuse_wikilinks = false\n' > "$vault/.exhaust/settings.ini"
reset_state
printf 'wait 1200\nmove 700 420\ndown 700 420\nup 700 420\nwait 200\nkey enter\ntext [\ntext [\ntext #\ntext S\ntext e\ntext c\nwait 600\nkey enter\nwait 1800\nquit\n' > "$work/self_md.script"
EXHAUST_OPEN=Home.md EXHAUST_SCRIPT="$work/self_md.script" $lim "$exe" "$vault" >"$work/self_md.log" 2>&1
if grep -q '^\[Second part\](#Second%20part)$' "$vault/Home.md" && ! grep -q '\[\[' "$vault/Home.md"; then echo "ok: a heading of the same note is written as a Markdown link when use_wikilinks is off"; else echo "FAILED: a heading of the same note with use_wikilinks off: $(cat "$vault/Home.md")"; fail=1; fi
# a click on [[#Heading]] in live preview puts the caret at that heading of the same note: what is typed next lands there (ISSUES 119 i)
vault="$work/self_jump"; rm -rf "$vault"; mkdir -p "$vault"
python3 -I -c "
import sys
open(sys.argv[1],'w').write('# Top\\n\\nGo to [[#Far away]] now.\\n\\n'+''.join('Line %d of filler text.\\n\\n'%i for i in range(60))+'# Far away\\n\\nEnd.\\n')" "$vault/N.md"
reset_state
printf 'wait 1500\nmove 430 213\ndown 430 213\nup 430 213\nwait 600\ntext X\nwait 1800\nquit\n' > "$work/self_jump.script"
EXHAUST_OPEN=N.md EXHAUST_SCRIPT="$work/self_jump.script" $lim "$exe" "$vault" >"$work/self_jump.log" 2>&1
if grep -q '^X# Far away$' "$vault/N.md" && grep -q '^Go to \[\[#Far away\]\] now.$' "$vault/N.md"; then echo "ok: a click on a link to a heading of the same note moves the caret to it"; else echo "FAILED: a click on [[#Heading]]: $(grep -n 'X' "$vault/N.md")"; fail=1; fi
vault="$work/title_half"; rm -rf "$vault"; mkdir -p "$vault"
python3 -I -c "
import sys
open(sys.argv[1],'w').write('# Head\\n\\n'+''.join('Line %d.\\n\\n'%i for i in range(60)))" "$vault/Note.md"
reset_state
printf 'wait 1500\nwheel 500 300 -0.25\nwait 600\nmove 420 74\ndown 420 74\nup 420 74\nwait 600\nmove 420 213\ndown 420 213\nup 420 213\nwait 300\ntext Y\nwait 1800\nquit\n' > "$work/title_half.script"
EXHAUST_OPEN=Note.md EXHAUST_SCRIPT="$work/title_half.script" $lim "$exe" "$vault" >"$work/title_half.log" 2>&1
if grep -q '^Line 0\.Y$' "$vault/Note.md" && [ -f "$vault/Note.md" ]; then echo "ok: a click on a half-scrolled title brings the note to its top (ISSUES 26)"; else echo "FAILED: half-scrolled title: $(grep -n 'Y' "$vault/Note.md" | head -3)"; fail=1; fi
vault="$work/insert_att"; rm -rf "$vault"; mkdir -p "$vault"
printf '# Welcome\n\nHello.\n' > "$vault/Home.md"
reset_state
printf 'wait 1000\nkey mod+p\nwait 400\ntext Insert attachment\nwait 400\nkey enter\nwait 3000\nquit\n' > "$work/insert_att.script"
EXHAUST_INSERT_ATTACHMENT="$work/dropsrc/pic.png" EXHAUST_OPEN=Home.md EXHAUST_SCRIPT="$work/insert_att.script" $lim "$exe" "$vault" >"$work/insert_att.log" 2>&1
if cmp -s "$work/dropsrc/pic.png" "$vault/pic.png" && grep -q '!\[\[pic.png\]\]' "$vault/Home.md" && grep -q '# Welcome' "$vault/Home.md" && grep -q 'Hello\.' "$vault/Home.md"; then echo "ok: Insert attachment from the command palette copies the chosen file and links it in the note"; else echo "FAILED: Insert attachment (note: $(cat "$vault/Home.md"); log: $(tail -2 "$work/insert_att.log"))"; fail=1; fi
sess_tabs() {   # the path of the active tab and the paths of all tabs, from the session file
python3 - "$(find "$work" -name session.ini | head -1)" <<'PY'
import sys,re
t=open(sys.argv[1],encoding='utf-8').read()
secs={}; cur=None
for l in t.splitlines():
    m=re.match(r'\[(.+)\]$',l)
    if m: cur=m.group(1); secs[cur]={}; continue
    if cur and '=' in l:
        k,v=l.split('=',1); secs[cur][k.strip()]=v.strip()
a=secs.get('layout',{}).get('active_tab','')
tabs=sorted(secs[s].get('path','') for s in secs if s.startswith('tab.'))
print(secs.get('tab.'+a,{}).get('path','?') + ' ' + ','.join(tabs))
PY
}
for mode in true false; do
    vault="$work/link_follow_$mode"; rm -rf "$vault"; mkdir -p "$vault/.exhaust" "$vault/Notes"
    printf '# Welcome\n\nGo to [[Alpha]] and [Beta](Notes/Beta.md).\n' > "$vault/Home.md"
    printf 'Alpha\n' > "$vault/Alpha.md"; printf 'Beta\n' > "$vault/Notes/Beta.md"
    printf '[editor]\ndefault_view = reading\n[files]\nalways_focus_new_tabs = %s\n' "$mode" > "$vault/.exhaust/settings.ini"
    reset_state
    printf 'wait 1500\nmove 402 228\ndown 402 228\nup 402 228\nwait 1200\nquit\n' > "$work/link_alpha.script"
    EXHAUST_OPEN=Home.md EXHAUST_SCRIPT="$work/link_alpha.script" $lim "$exe" "$vault" >"$work/link_alpha_$mode.log" 2>&1
    got=$(sess_tabs)
    if [ "$mode" = true ]; then want="Alpha.md Alpha.md,Home.md"; else want="Home.md Alpha.md,Home.md"; fi
    if [ "$got" = "$want" ]; then echo "ok: always_focus_new_tabs = $mode: a click on [[Alpha]] leaves the tabs as '$got'"; else echo "FAILED: always_focus_new_tabs = $mode: tabs are '$got', expected '$want'"; fail=1; fi
done
reset_state
printf 'wait 1500\nmove 472 228\ndown 472 228\nup 472 228\nwait 1200\nquit\n' > "$work/link_beta.script"
EXHAUST_OPEN=Home.md EXHAUST_SCRIPT="$work/link_beta.script" $lim "$exe" "$work/link_follow_true" >"$work/link_beta.log" 2>&1
got=$(sess_tabs)
if [ "$got" = "Notes/Beta.md Home.md,Notes/Beta.md" ] || echo "$got" | grep -q "^Notes/Beta.md "; then echo "ok: a click on [Beta](Notes/Beta.md) opens the note in the other folder ($got)"; else echo "FAILED: a Markdown link to a note in another folder was not followed: '$got' ($(tail -1 "$work/link_beta.log"))"; fail=1; fi
reset_state

# pasting a picture (formats.md, "Dropping files into a note"): with no text on the clipboard and a picture there, Ctrl+V saves it as "Pasted image ...png"
# in the attachment place and writes the link at the caret; the bytes are the ones on the clipboard; with text on the clipboard the text is pasted
reset_state
printf '\211PNG\r\n\032\npicture-bytes-0123456789' > "$work/clip.png"
run paste_picture "wait 1000
move 500 300
down 500 300
up 500 300
wait 200
clipimage $work/clip.png
wait 200
key mod+v
wait 3000
quit" Home.md
pasted=$(ls "$work/paste_picture" | grep '^Pasted image [0-9]*\.png$' | head -1)
if [ -n "$pasted" ] && cmp -s "$work/clip.png" "$work/paste_picture/$pasted"; then echo "ok: a pasted picture is saved as an attachment, byte for byte"; else echo "FAILED: the pasted picture was not saved (see $work/paste_picture.log)"; fail=1; fi
if [ -n "$pasted" ] && grep -qF "![[$pasted]]" "$work/paste_picture/Home.md" && grep -q 'Hello\.' "$work/paste_picture/Home.md"; then echo "ok: the link to the pasted picture is in the note"; else echo "FAILED: no link to the pasted picture: $(cat "$work/paste_picture/Home.md")"; fail=1; fi
reset_state
# text on the clipboard still pastes as text
run paste_text "wait 1000
move 500 300
down 500 300
up 500 300
wait 200
key mod+a
key mod+c
key right
key mod+v
wait 2500
quit" Home.md
if [ "$(grep -c 'Hello\.' "$work/paste_text/Home.md")" = "2" ] && ! ls "$work/paste_text" | grep -q Pasted; then echo "ok: text still pastes as text"; else echo "FAILED: pasting text changed: $(cat "$work/paste_text/Home.md")"; fail=1; fi
reset_state

# the context menu of text (W3): a right click on a misspelled word opens a menu; its first suggestion, chosen with the mouse, replaces the word in the note
run context_menu "wait 1000
move 500 300
down 500 300
up 500 300
wait 200
key ctrl+end
text  teh words
wait 400
rdown 355 237
wait 400
shot $work/context_menu.ppm
down 415 256
up 415 256
wait 2500
quit" Home.md
if grep -q ' the words' "$work/context_menu/Home.md" && ! grep -q 'teh' "$work/context_menu/Home.md"; then echo "ok: a right click on a misspelled word offers suggestions, and the first one replaced the word in the note"; else echo "FAILED: the context menu's suggestion did not change the note: $(cat "$work/context_menu/Home.md")"; fail=1; fi
reset_state

# the same from the keyboard (W3): Shift+F10 opens the menu at the caret, and Enter chooses its first entry (the first suggestion)
run context_menu_key "wait 1000
move 500 300
down 500 300
up 500 300
wait 200
key ctrl+end
text  teh
wait 400
key shift+f10
wait 400
key enter
wait 2500
quit" Home.md
if grep -q ' the$' "$work/context_menu_key/Home.md" && ! grep -q 'teh' "$work/context_menu_key/Home.md"; then echo "ok: Shift+F10 opened the context menu at the caret and Enter replaced the misspelled word"; else echo "FAILED: the keyboard route of the context menu did not change the note: $(cat "$work/context_menu_key/Home.md")"; fail=1; fi

# the properties edited where they are drawn (W6b): a click on a value opens its box, Enter writes it; the last row adds a property; nothing else in the note changes
run prop_edit "wait 1000
move 480 150
down 480 150
up 480 150
wait 300
text  B
wait 200
key enter
wait 400
down 400 369
up 400 369
wait 300
text mood
wait 200
key enter
wait 300
text good
wait 200
key enter
wait 300
shot $work/prop_edit.ppm
wait 2500
quit" Home.md '---
title: Plan
done: false
count: 3
due: 2026-12-04
tags: [a, b]
aliases:
  - x
---

# Plan

Body line one.
'
if [ "$(cat "$work/prop_edit/Home.md")" = "$(printf -- '---\ntitle: Plan B\ndone: false\ncount: 3\ndue: 2026-12-04\ntags: [a, b]\naliases:\n  - x\nmood: good\n---\n\n# Plan\n\nBody line one.\n')" ]; then echo "ok: a value of the drawn properties was edited in place and a property was added, and no other line of the note changed"; else echo "FAILED: the drawn properties' edit changed the note wrongly: $(cat "$work/prop_edit/Home.md")"; fail=1; fi

# a list of the drawn properties is edited as chips (W6c): a chip for each word, commas make chips, an empty Enter commits; the other properties' lines stay as they were
run prop_chips "wait 1000
move 480 295
down 480 295
up 480 295
wait 300
text c
wait 100
key enter
wait 200
text d, e
wait 100
key enter
wait 200
key enter
wait 400
down 480 330
up 480 330
wait 300
text y
wait 100
key enter
wait 200
key enter
wait 2500
quit" Home.md '---
title: Plan
done: false
count: 3
due: 2026-12-04
tags: [a, b]
aliases:
  - x
---

# Plan

Body line one.
'
if [ "$(cat "$work/prop_chips/Home.md")" = "$(printf -- '---\ntitle: Plan\ndone: false\ncount: 3\ndue: 2026-12-04\ntags: [a, b, c, d, e]\naliases:\n  - x\n  - y\n---\n\n# Plan\n\nBody line one.\n')" ]; then echo "ok: a list of the drawn properties was edited as chips, in two properties, and no other line of the note changed"; else echo "FAILED: the chips' edit changed the note wrongly: $(cat "$work/prop_chips/Home.md")"; fail=1; fi

# a date of the drawn properties is picked on a calendar (W6d): a click on the value opens its box with a month calendar, a click on a day writes it and closes the box
run prop_date "wait 1000
move 480 259
down 480 259
up 480 259
wait 300
down 599 394
up 599 394
wait 2500
quit" Home.md '---
title: Plan
done: false
count: 3
due: 2026-12-04
tags: [a, b]
aliases:
  - x
---

# Plan

Body line one.
'
if [ "$(cat "$work/prop_date/Home.md")" = "$(printf -- '---\ntitle: Plan\ndone: false\ncount: 3\ndue: 2026-12-09\ntags: [a, b]\naliases:\n  - x\n---\n\n# Plan\n\nBody line one.\n')" ]; then echo "ok: a date of the drawn properties was picked on the calendar, and no other line of the note changed"; else echo "FAILED: the calendar's pick changed the note wrongly: $(cat "$work/prop_date/Home.md")"; fail=1; fi
reset_state

# numbered lists keep their numbers (W4): Enter in the middle of a list renumbers the items after the new one
run list_renumber "wait 1000
move 500 300
down 500 300
up 500 300
wait 200
key ctrl+end
key enter
text 1. one
key enter
text two
key enter
text three
key up
key up
key end
key enter
text new
wait 2500
quit" Home.md
if grep -q '^1\. one$' "$work/list_renumber/Home.md" && grep -q '^2\. new$' "$work/list_renumber/Home.md" && grep -q '^3\. two$' "$work/list_renumber/Home.md" && grep -q '^4\. three$' "$work/list_renumber/Home.md"; then echo "ok: Enter in a numbered list renumbered the items after the new one"; else echo "FAILED: the numbered list was not renumbered: $(cat "$work/list_renumber/Home.md")"; fail=1; fi
reset_state

# tabs by number and by Ctrl+Tab (W2): a session with three tabs is written into the state the first run made, the program is started on it and a key pressed
run tabs_seed 'wait 800
quit' Home.md
tsession=$(find "$work" -name session.ini -newer "$work/tabs_seed.script" | head -1)
tab_block() {      # id path
    printf '\n[tab.%s]\npath = %s\nview = note\nmode = live\npinned = false\nstacked = false\ngroup = 1\ncursor_line = 0\ncursor_column = 0\nscroll_y = 0.0\n' "$1" "$2" >> "$tsession"
}
tabs_session() {   # the active tab: 1, 2 or 3
    printf '[session]\nversion = 1\n\n[window.1]\nmain = true\nx = 0\ny = 0\nwidth = 1100\nheight = 750\nmaximized = false\nroot = g1\n\n[layout]\nleft_visible = true\nright_visible = true\nleft_width = 260\nright_width = 300\nopen_panels = \nactive_tab = %s\nactive_group = 1\n\n[group.1]\ntabs = 1,2,3\nactive = %s\nhistory_pos = 0\nhistory_0 = Home.md|note|0|0|0.0\n' "$1" "$1" > "$tsession"
    tab_block 1 Home.md; tab_block 2 Alpha.md; tab_block 3 Box/Inner.md
}
active_path() {    # the path of the tab the saved session says is active
    n=$(sed -n 's/^active_tab = //p' "$1" | head -1)
    awk -v n="$n" '$0 == "[tab." n "]" { f = 1; next } f && /^path = / { sub(/^path = /, ""); print; exit }' "$1"
}
tab_key() {        # description start-tab keys expected-path
    tabs_session "$2"
    printf '%s\n' "wait 1000
$3
wait 500
quit" > "$work/tabs_key.script"
    vault="$work/tabs_seed"
    unset EXHAUST_OPEN
    if command -v timeout >/dev/null 2>&1; then lim="timeout 60"; else lim=""; fi
    EXHAUST_SCRIPT="$work/tabs_key.script" $lim "$exe" "$vault" >"$work/tabs_key.log" 2>&1
    got=$(active_path "$tsession")
    if [ "$got" = "$4" ]; then echo "ok: $1"; else echo "FAILED: $1 (the active tab is '$got', not '$4')"; fail=1; fi
}
if [ -n "$tsession" ]; then
    tab_key "go to tab 3 by number" 1 "key mod+3" "Box/Inner.md"
    tab_key "go to the last tab" 1 "key mod+9" "Box/Inner.md"
    tab_key "Ctrl+Tab goes to the next tab" 1 "key ctrl+tab" "Alpha.md"
    tab_key "Ctrl+Shift+Tab from the first tab goes round to the last" 1 "key ctrl+shift+tab" "Box/Inner.md"
    tab_key "a number past the last tab does nothing" 2 "key mod+7" "Alpha.md"
else echo "FAILED: the first run left no session to start from"; fail=1; fi
reset_state

# A report of a sanitizer in the program's own output fails the script (ISSUES 126). The program's output goes to a log file and only what ends up on disk is checked above, so
# a heap-use-after-free in the real program (found by ASan in a rename's frame) passed this test in every CI run. A build without a sanitizer prints none of these lines.
if grep -E 'ERROR: (Address|Leak)Sanitizer|runtime error: ' "$work"/*.log 2>/dev/null | head -5 | grep -q .; then
    echo "FAILED: a sanitizer reported in the program's output (each report once, with its first lines):"
    for log in $(grep -lE 'ERROR: (Address|Leak)Sanitizer|runtime error: ' "$work"/*.log); do
        echo "--- $(basename "$log")"; grep -m2 -A12 -E 'ERROR: (Address|Leak)Sanitizer|runtime error: ' "$log"
    done | head -400
    fail=1
fi
exit $fail
