#!/bin/sh
# app_scripts_view (W9): the real program, headless, driven by scripted input (EXHAUST_SCRIPT, see src/main.c): find in reading mode, and the folds and the callouts'
# fold state that the session keeps. Kept apart from app_scripts.sh, whose runs add up to the five minutes its ctest timeout allows.
# Usage: app_scripts_view.sh <exhaust-binary>
exe="$1"
[ -x "$exe" ] || { echo "usage: app_scripts_view.sh <exhaust>"; exit 2; }
work=$(mktemp -d "${TMPDIR:-/tmp}/exhaust_app_view.XXXXXX") || exit 2
trap 'rm -rf "$work"' EXIT
fail=0
export SDL_VIDEODRIVER=dummy SDL_RENDER_DRIVER=software
export XDG_CONFIG_HOME="$work/cfg" XDG_DATA_HOME="$work/data" XDG_CACHE_HOME="$work/cache" HOME="$work/home"
mkdir -p "$work/cfg" "$work/data" "$work/cache" "$work/home"
# the program keeps its state in XDG folders on Linux and in $HOME/Library on a Mac, so a reset clears both
reset_state() { rm -rf "$work/data" "$work/cfg" "$work/cache" "$work/home"; mkdir -p "$work/cfg" "$work/data" "$work/cache" "$work/home"; }

# view state that stays (W9, formats.md "View state that stays (W9)"): Ctrl+F in reading mode highlights the matches of the text the page shows (not a shut callout's),
# the folds of a note and the callouts a reader toggled are in the session and come back after a restart
find_reading_vault() {
    vault="$work/$1"; rm -rf "$vault"; mkdir -p "$vault/.exhaust"
    printf '[editor]\ndefault_view = reading\n' > "$vault/.exhaust/settings.ini"
    printf '# Home\n\nThe quick brown needle jumps over the lazy dog. Another needle here.\n\n> [!note]- Closed one\n> secret needle inside\n\n> [!tip] Open one\n> visible needle here\n\n- list needle item\n' > "$vault/Home.md"
}
find_reading_vault find_read; reset_state
printf 'wait 1200\nkey mod+f\nwait 300\ntext needle\nwait 600\nshot %s/find_a.ppm\nkey mod+a\ntext zzzz\nwait 600\nshot %s/find_b.ppm\nquit\n' "$work" "$work" > "$work/find_read.script"
if command -v timeout >/dev/null 2>&1; then lim="timeout 60"; else lim=""; fi
EXHAUST_OPEN=Home.md EXHAUST_SCRIPT="$work/find_read.script" $lim "$exe" "$work/find_read" >"$work/find_read.log" 2>&1
cat > "$work/find_cmp.py" <<'PY'
import sys
def load(p):
    d=open(p,'rb').read()
    parts=d.split(b'\n',3)
    w,h=map(int,parts[1].split())
    return w,h,parts[3]
w,h,a=load(sys.argv[1]); w2,h2,b=load(sys.argv[2])
if (w,h)!=(w2,h2): sys.exit(1)
# a (the pattern needle) and b (a pattern nothing matches) have the same layout; the matches show as bands of another color behind the words, and the rows of the shut callout
# (about y 322 to 366 with the find bar open) are the same in both: its text is not drawn, so it is not searched
def region_diff(x0,y0,x1,y1):
    n=0
    for y in range(y0,y1):
        o=(y*w+x0)*3
        n+=sum(1 for x in range(x1-x0) if a[o+x*3:o+x*3+3]!=b[o+x*3:o+x*3+3])
    return n
page=region_diff(330,240,800,500)
shut=region_diff(330,330,780,365)
sys.exit(0 if page>3000 and shut==0 else 1)
PY
if python3 -I "$work/find_cmp.py" "$work/find_a.ppm" "$work/find_b.ppm"; then echo "ok: Ctrl+F in reading mode highlights the matches in the text of the page and not in a shut callout"; else echo "FAILED: Ctrl+F in reading mode highlights the matches in the text of the page and not in a shut callout"; fail=1; fi
sess_key() {   # the value of key $1 of section $2 in the newest session file
    awk -v sec="[$2]" -v key="$1" '$0 == sec { f = 1; next } /^\[/ { f = 0 } f && index($0, key " = ") == 1 { sub(key " = ", ""); print; exit }' "$(find "$work" -name session.ini | head -1)"
}
# folds: "Toggle fold on the current line" at the first line folds the heading; after a restart the heading is still folded, so the same command opens it
vault="$work/fold_keep"; rm -rf "$vault"; mkdir -p "$vault"
printf '# One\nintro\n## Two\na\nb\n## Three\nc\n' > "$vault/Home.md"
printf '# One\nintro\n## Two\na\nb\n## Three\nc\n' > "$work/fold_keep.orig"
reset_state
printf 'wait 1000\nkey mod+p\nwait 400\ntext Toggle fold on the current line\nwait 400\nkey enter\nwait 800\nquit\n' > "$work/fold_keep.script"
EXHAUST_OPEN=Home.md EXHAUST_SCRIPT="$work/fold_keep.script" $lim "$exe" "$vault" >"$work/fold_keep.log" 2>&1
f1=$(sess_key folds tab.1)
EXHAUST_OPEN=Home.md EXHAUST_SCRIPT="$work/fold_keep.script" $lim "$exe" "$vault" >"$work/fold_keep2.log" 2>&1
f2=$(sess_key folds tab.1)
if [ "$f1" = "0" ] && [ -z "$f2" ] && cmp -s "$vault/Home.md" "$work/fold_keep.orig"; then echo "ok: a folded heading is saved in the session and is still folded after a restart (and the note is untouched)"; else echo "FAILED: a folded heading is saved in the session and is still folded after a restart (first run '$f1', second '$f2')"; fail=1; fi
# callouts: a click on a shut callout's title opens it and the session says so; after a restart it is still open, so a second click shuts it and the session forgets it
find_reading_vault callout_keep; reset_state
printf 'wait 1200\nmove 397 301\ndown 397 301\nup 397 301\nwait 500\nquit\n' > "$work/callout_keep.script"
EXHAUST_OPEN=Home.md EXHAUST_SCRIPT="$work/callout_keep.script" $lim "$exe" "$work/callout_keep" >"$work/callout_keep.log" 2>&1
c1=$(sess_key callouts tab.1)
EXHAUST_OPEN=Home.md EXHAUST_SCRIPT="$work/callout_keep.script" $lim "$exe" "$work/callout_keep" >"$work/callout_keep2.log" 2>&1
c2=$(sess_key callouts tab.1)
case "$c1" in o????????????????) c1ok=1 ;; *) c1ok=0 ;; esac
if [ "$c1ok" = 1 ] && [ -z "$c2" ]; then echo "ok: a callout the reader opened is saved in the session and is still open after a restart"; else echo "FAILED: a callout the reader opened is saved in the session and is still open after a restart (first run '$c1', second '$c2')"; fail=1; fi
reset_state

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
# a plain click in live preview follows a link and flips a task box (GitHub issues 4, 6 and 7; ISSUES 132): until then a click on a drawn link only moved the caret into it and a click on a
# drawn box did nothing, and only Ctrl+click followed a link. Reading mode flips a box too. The notes are made fresh each time: a saved session would put the caret on the clicked line.
for kind in wiki md; do
    vault="$work/lp_link_$kind"; rm -rf "$vault"; mkdir -p "$vault/.exhaust" "$vault/Notes"
    printf '# Welcome\n\nGo to [[Alpha]] and [Beta](Notes/Beta.md).\n\n- [ ] one\n- [x] two\n' > "$vault/Home.md"
    printf 'Alpha\n' > "$vault/Alpha.md"; printf 'Beta\n' > "$vault/Notes/Beta.md"
    printf '[files]\nalways_focus_new_tabs = true\n' > "$vault/.exhaust/settings.ini"
    reset_state
    if [ "$kind" = wiki ]; then at="402 213"; want="Alpha.md Alpha.md,Home.md"; else at="472 213"; want="Notes/Beta.md Home.md,Notes/Beta.md"; fi
    set -- $at
    printf 'wait 1500\nmove %s %s\ndown %s %s\nup %s %s\nwait 1200\nquit\n' "$1" "$2" "$1" "$2" "$1" "$2" > "$work/lp_link_$kind.script"
    EXHAUST_OPEN=Home.md EXHAUST_SCRIPT="$work/lp_link_$kind.script" $lim "$exe" "$vault" >"$work/lp_link_$kind.log" 2>&1
    got=$(sess_tabs)
    if [ "$got" = "$want" ]; then echo "ok: live preview: a plain click on a $kind link opens the note ($got)"; else echo "FAILED: live preview: a plain click on a $kind link left the tabs as '$got', expected '$want'"; fail=1; fi
done
vault="$work/lp_box"; rm -rf "$vault"; mkdir -p "$vault"
printf '# Welcome\n\nGo to [[Alpha]].\n\n- [ ] one\n- [x] two\n' > "$vault/Home.md"
reset_state
printf 'wait 1500\nmove 349 260\ndown 349 260\nup 349 260\nwait 2500\nquit\n' > "$work/lp_box.script"
EXHAUST_OPEN=Home.md EXHAUST_SCRIPT="$work/lp_box.script" $lim "$exe" "$vault" >"$work/lp_box.log" 2>&1
if [ "$(cat "$vault/Home.md")" = "$(printf '# Welcome\n\nGo to [[Alpha]].\n\n- [x] one\n- [x] two')" ]; then echo "ok: live preview: a click on a drawn task box flips it and changes nothing else"; else echo "FAILED: live preview: the task box did not flip, or more than the box changed:"; cat -A "$vault/Home.md"; fail=1; fi
vault="$work/rd_box"; rm -rf "$vault"; mkdir -p "$vault/.exhaust"
printf '# Welcome\n\nGo to [[Alpha]].\n\n- [ ] one\n- [x] two\n' > "$vault/Home.md"
printf '[editor]\ndefault_view = reading\n' > "$vault/.exhaust/settings.ini"
reset_state
printf 'wait 1500\nmove 351 272\ndown 351 272\nup 351 272\nwait 600\nmove 351 307\ndown 351 307\nup 351 307\nwait 2500\nquit\n' > "$work/rd_box.script"
EXHAUST_OPEN=Home.md EXHAUST_SCRIPT="$work/rd_box.script" $lim "$exe" "$vault" >"$work/rd_box.log" 2>&1
if [ "$(cat "$vault/Home.md")" = "$(printf '# Welcome\n\nGo to [[Alpha]].\n\n- [x] one\n- [ ] two')" ]; then echo "ok: reading mode: a click on a task box flips it, the next click flips the other, and nothing else changes"; else echo "FAILED: reading mode: the task boxes did not flip as clicked:"; cat -A "$vault/Home.md"; fail=1; fi
reset_state

# the title keeps no selection once it loses the focus (GitHub issue 8, ISSUES 131): Ctrl+A in the title, then a click in the text, left the title highlighted beside the caret.
# The picture is the proof: no pixel of the selection color (the theme's, over the background) is left where the title is.
vault="$work/title_sel"; rm -rf "$vault"; mkdir -p "$vault"
printf 'First line of text\nSecond line\n' > "$vault/N.md"
reset_state
printf 'wait 1500\nmove 360 89\ndown 360 89\nup 360 89\nwait 200\nkey mod+a\nwait 300\nshot %s/title_sel_a.ppm\nmove 400 141\ndown 400 141\nup 400 141\nwait 400\nshot %s/title_sel_b.ppm\nquit\n' "$work" "$work" > "$work/title_sel.script"
EXHAUST_OPEN=N.md EXHAUST_SCRIPT="$work/title_sel.script" $lim "$exe" "$vault" >"$work/title_sel.log" 2>&1
cat > "$work/sel_count.py" <<'PY'
import sys
d=open(sys.argv[1],'rb').read()
parts=d.split(b'\n',3)
w,h=map(int,parts[1].split()); px=parts[3]
n=0
for y in range(60,115):
    for x in range(335,400):
        r,g,b=px[(y*w+x)*3:(y*w+x)*3+3]
        if abs(r-65)<=10 and abs(g-56)<=10 and abs(b-111)<=12: n+=1
print(n)
PY
sel_a=$(python3 -I "$work/sel_count.py" "$work/title_sel_a.ppm" 2>/dev/null); sel_b=$(python3 -I "$work/sel_count.py" "$work/title_sel_b.ppm" 2>/dev/null)
if [ -n "$sel_a" ] && [ "$sel_a" -gt 200 ] && [ "$sel_b" = 0 ]; then echo "ok: the title is highlighted while it has the focus and not once the text has it ($sel_a pixels, then $sel_b)"; else echo "FAILED: the title's selection (pixels of the selection color before and after a click in the text: '$sel_a' and '$sel_b', expected more than 200 and 0)"; fail=1; fi
reset_state

# a note name too long for its line (ISSUES 138): the title is one line ending in "..." while it is not typed in, wraps to show the whole name while it is, and the name is not changed by being cut
vault="$work/title_long"; rm -rf "$vault"; mkdir -p "$vault"
longname=Averyveryverylongnotenamewithnospacesatallthatkeepsgoingonandonandonforeverandever
printf '# Head\n\nText here.\n' > "$vault/$longname.md"
reset_state
printf 'wait 1500\nshot %s/title_long_a.ppm\nmove 420 74\ndown 420 74\nup 420 74\nwait 500\nshot %s/title_long_b.ppm\nmove 420 300\ndown 420 300\nup 420 300\nwait 500\nshot %s/title_long_c.ppm\nquit\n' "$work" "$work" "$work" > "$work/title_long.script"
EXHAUST_OPEN="$longname.md" EXHAUST_SCRIPT="$work/title_long.script" $lim "$exe" "$vault" >"$work/title_long.log" 2>&1
cat > "$work/second_row.py" <<'PY'
import sys
d=open(sys.argv[1],'rb').read()
parts=d.split(b'\n',3)
w,h=map(int,parts[1].split()); px=parts[3]
n=0
for y in range(118,138):
    for x in range(335,780):
        r,g,b=px[(y*w+x)*3:(y*w+x)*3+3]
        if r+g+b>450: n+=1
print(n)
PY
ra=$(python3 -I "$work/second_row.py" "$work/title_long_a.ppm" 2>/dev/null); rb=$(python3 -I "$work/second_row.py" "$work/title_long_b.ppm" 2>/dev/null); rc=$(python3 -I "$work/second_row.py" "$work/title_long_c.ppm" 2>/dev/null)
if [ "$ra" = 0 ] && [ -n "$rb" ] && [ "$rb" -gt 50 ] && [ "$rc" = 0 ] && [ -f "$vault/$longname.md" ] && [ "$(ls "$vault" | wc -l | tr -d " ")" = 1 ]; then echo "ok: a long note name is one line with an ellipsis, wraps while it is typed in, and is not renamed"; else echo "FAILED: a long title (text pixels under its first row: '$ra', '$rb' while typed in, '$rc'; files: $(ls "$vault"))"; fail=1; fi
reset_state

# a name typed in the title is made when the mode changes (ISSUES 29): Ctrl+E swapped the tab's content, freed the title before it ever lost the focus, and the typed name was dropped
vault="$work/title_mode"; rm -rf "$vault"; mkdir -p "$vault"
printf 'body\n' > "$vault/N.md"
reset_state
printf 'wait 1200\nmove 358 89\ndown 358 89\nup 358 89\nwait 200\ntext  Two\nwait 300\nkey mod+e\nwait 1500\nquit\n' > "$work/title_mode.script"
EXHAUST_OPEN=N.md EXHAUST_SCRIPT="$work/title_mode.script" $lim "$exe" "$vault" >"$work/title_mode.log" 2>&1
if [ -f "$vault/N Two.md" ] && [ ! -e "$vault/N.md" ] && [ "$(cat "$vault/N Two.md")" = "body" ]; then echo "ok: a name typed in the title is made when Ctrl+E changes the mode, and the note's text is untouched"; else echo "FAILED: the name typed in the title was lost on Ctrl+E (files: $(ls "$vault"))"; fail=1; fi
reset_state

# two quick clicks in different places are two single clicks (ISSUES 127): the second used to count as a double click, select the word under it, and the next typed letter replaced the word
vault="$work/click_series"; rm -rf "$vault"; mkdir -p "$vault"
printf 'aaa bbb ccc ddd eee fff ggg hhh\n' > "$vault/N.md"
reset_state
printf 'wait 1500\nmove 350 141\ndown 350 141\nup 350 141\nmove 450 141\ndown 450 141\nup 450 141\ntext Q\nwait 2500\nquit\n' > "$work/click_series.script"
EXHAUST_OPEN=N.md EXHAUST_SCRIPT="$work/click_series.script" $lim "$exe" "$vault" >"$work/click_series.log" 2>&1
if [ "$(tr -d Q < "$vault/N.md")" = "aaa bbb ccc ddd eee fff ggg hhh" ] && grep -q 'Q' "$vault/N.md"; then echo "ok: two quick clicks in different places do not select a word, and the next letter is inserted"; else echo "FAILED: a quick second click elsewhere replaced text: $(cat "$vault/N.md")"; fail=1; fi
reset_state

# Tab at the start of a line moves the text (ISSUES 129): a tab was drawn with no width, so the line changed in the file and nothing moved on the screen, in a plain line and in a list
vault="$work/tab_indent"; rm -rf "$vault"; mkdir -p "$vault"
printf 'nnn\n' > "$vault/N.md"
reset_state
printf 'wait 1500\nmove 345 141\ndown 345 141\nup 345 141\nkey left\nkey left\nkey left\nwait 200\nshot %s/tab_a.ppm\nkey tab\nwait 400\nshot %s/tab_b.ppm\nquit\n' "$work" "$work" > "$work/tab_indent.script"
EXHAUST_OPEN=N.md EXHAUST_SCRIPT="$work/tab_indent.script" $lim "$exe" "$vault" >"$work/tab_indent.log" 2>&1
cat > "$work/left_edge.py" <<'PY'
import sys
d=open(sys.argv[1],'rb').read()
parts=d.split(b'\n',3)
w,h=map(int,parts[1].split()); px=parts[3]
best=None
for y in range(125,160):
    for x in range(330,700):
        r,g,b=px[(y*w+x)*3:(y*w+x)*3+3]
        if r>140 and g>140 and b>150:
            if best is None or x<best: best=x
            break
print(-1 if best is None else best)
PY
edge_a=$(python3 -I "$work/left_edge.py" "$work/tab_a.ppm" 2>/dev/null); edge_b=$(python3 -I "$work/left_edge.py" "$work/tab_b.ppm" 2>/dev/null)
if [ "$(cat "$vault/N.md" | head -c 1 | od -An -c | tr -d ' ')" = '\t' ] && [ -n "$edge_a" ] && [ "$edge_a" -gt 0 ] && [ "$edge_b" -ge $((edge_a + 12)) ]; then echo "ok: Tab at the start of a line moves the text to the right ($edge_a to $edge_b px)"; else echo "FAILED: Tab at the start of a line did not move the text ($edge_a to $edge_b px; first byte of the file: $(head -c 1 "$vault/N.md" | od -An -c))"; fail=1; fi
reset_state

# Tables from the right-click menu (ISSUES 134): a right click in a note offers Insert table (the clipboard is empty, so no Paste), and choosing it writes the table into the note as a
# block of its own (a blank line above and below it) that is DRAWN with its first cell active (the accent-coloured frame of a cell), and what is typed and Tab go into the cells
vault="$work/menu_table"; rm -rf "$vault"; mkdir -p "$vault"
printf '# Notes\n\nSome words here.\n\nAfter the table.\n' > "$vault/N.md"
reset_state
printf 'wait 1500\nmove 700 213\nrdown 700 213\nwait 500\nkey down\nkey enter\nwait 1500\nshot %s/menu_table.ppm\ntext x\nkey tab\ntext y\nwait 800\nquit\n' "$work" > "$work/menu_table.script"
EXHAUST_OPEN=N.md EXHAUST_SCRIPT="$work/menu_table.script" $lim "$exe" "$vault" >"$work/menu_table.log" 2>&1
cat > "$work/cell_frame.py" <<'PY'
import sys
d=open(sys.argv[1],'rb').read()
parts=d.split(b'\n',3)
w,h=map(int,parts[1].split()); px=parts[3]
n=0
for y in range(236,300):
    for x in range(335,470):
        if tuple(px[(y*w+x)*3:(y*w+x)*3+3])==(129,103,235): n+=1
print(n)
PY
frame=$(python3 -I "$work/cell_frame.py" "$work/menu_table.ppm" 2>/dev/null)
if [ "$(cat "$vault/N.md")" = "$(printf '# Notes\n\nSome words here.\n\n| x| y|\n|---|---|\n| | |\n\nAfter the table.')" ] && [ -n "$frame" ] && [ "$frame" -gt 100 ]; then echo "ok: the right-click menu's Insert table writes a drawn table with blank lines round it, and typing and Tab fill its cells ($frame pixels of the cell frame)"; else echo "FAILED: Insert table (frame pixels '$frame'); the note is:"; cat "$vault/N.md"; fail=1; fi
reset_state

# A table as a spreadsheet: with a cell active, the strip under the table adds a row and the strip right of it a column (the caret goes into the new cell);
# a right click on a body cell makes it the active cell, and the menu's Column submenu aligns that column
vault="$work/sheet"; rm -rf "$vault"; mkdir -p "$vault"
printf '# Notes\n\n| Name | Qty | Price |\n|---|--:|--:|\n| Apples | 3 | 1.20 |\n| Pears | 12 | 0.80 |\n\nEnd.\n' > "$vault/G.md"
reset_state
printf 'wait 1500\nmove 380 230\ndown 380 230\nup 380 230\nwait 300\nmove 420 322\ndown 420 322\nup 420 322\nwait 300\ntext Kiwi\nwait 300\nmove 514 256\ndown 514 256\nup 514 256\nwait 300\ntext Note\nwait 300\nrdown 360 258\nwait 400\nmove 435 475\ndown 435 475\nup 435 475\nwait 400\nmove 650 385\ndown 650 385\nup 650 385\nwait 1600\nquit\n' > "$work/sheet.script"
EXHAUST_OPEN=G.md EXHAUST_SCRIPT="$work/sheet.script" $lim "$exe" "$vault" >"$work/sheet.log" 2>&1
if grep -q '^| Kiwi ' "$vault/G.md" && grep -q '^| Name .*| Note *|$' "$vault/G.md" && grep -q '^| :-*: |' "$vault/G.md"; then echo "ok: a table's strips add a row and a column, and a right click's Column submenu aligns the clicked cell's column"; else echo "FAILED: the table as a spreadsheet (strips, right click, Column submenu); the note is:"; cat "$vault/G.md"; fail=1; fi
reset_state

# The right-click menu of a tab (ISSUES 44): it is the pane's menu, with Move to right sidebar; the tab ends up in the right sidebar's group and the main pane has none
vault="$work/tab_menu"; rm -rf "$vault"; mkdir -p "$vault"
printf '# Notes\n\nSome words here.\n' > "$vault/N.md"
reset_state
printf 'wait 1500\nmove 328 15\nrdown 328 15\nwait 600\nkey down\nkey down\nkey down\nkey down\nkey down\nkey down\nkey down\nkey enter\nwait 1200\nquit\n' > "$work/tab_menu.script"
EXHAUST_OPEN=N.md EXHAUST_SCRIPT="$work/tab_menu.script" $lim "$exe" "$vault" >"$work/tab_menu.log" 2>&1
cat > "$work/side_tab.py" <<'PY'
import sys,re
t=open(sys.argv[1],encoding='utf-8').read()
secs={}; cur=None
for l in t.splitlines():
    m=re.match(r'\[(.+)\]$',l)
    if m: cur=m.group(1); secs[cur]={}; continue
    if cur and '=' in l:
        k,v=l.split('=',1); secs[cur][k.strip()]=v.strip()
rg=secs.get('layout',{}).get('right_group','')
print(1 if rg and secs.get('group.'+rg,{}).get('tabs','')!='' and all(v.get('tabs','')=='' for k,v in secs.items() if k.startswith('group.') and k!='group.'+rg) else 0)
PY
if [ "$(python3 -I "$work/side_tab.py" "$(find "$work" -name session.ini | head -1)" 2>/dev/null)" = 1 ]; then echo "ok: a right click on a tab opens the pane's menu, and Move to right sidebar moves the tab there"; else echo "FAILED: the right-click menu of a tab (Move to right sidebar)"; fail=1; fi
reset_state

# The graph in the right sidebar (ISSUES 44): the command palette's "Open graph view in the right sidebar" makes the graph a tab of the right sidebar's group
vault="$work/graph_side"; rm -rf "$vault"; mkdir -p "$vault"
printf '# Notes\n\nSee [[Other]].\n' > "$vault/N.md"; printf 'Other.\n' > "$vault/Other.md"
reset_state
printf 'wait 1500\nkey mod+p\nwait 400\ntext graph view in the right sidebar\nwait 400\nkey enter\nwait 1500\nquit\n' > "$work/graph_side.script"
EXHAUST_OPEN=N.md EXHAUST_SCRIPT="$work/graph_side.script" $lim "$exe" "$vault" >"$work/graph_side.log" 2>&1
cat > "$work/side_graph.py" <<'PY'
import sys,re
t=open(sys.argv[1],encoding='utf-8').read()
secs={}; cur=None
for l in t.splitlines():
    m=re.match(r'\[(.+)\]$',l)
    if m: cur=m.group(1); secs[cur]={}; continue
    if cur and '=' in l:
        k,v=l.split('=',1); secs[cur][k.strip()]=v.strip()
rg=secs.get('layout',{}).get('right_group','')
tabs=secs.get('group.'+rg,{}).get('tabs','').split(',') if rg else []
print(1 if any(secs.get('tab.'+x.strip(),{}).get('view','')=='graph' for x in tabs if x.strip()) else 0)
PY
if [ "$(python3 -I "$work/side_graph.py" "$(find "$work" -name session.ini | head -1)" 2>/dev/null)" = 1 ]; then echo "ok: the command opens the graph as a tab of the right sidebar"; else echo "FAILED: Open graph view in the right sidebar"; fail=1; fi
reset_state

# Show the title bar of tabs (ISSUES 41: its wiring in the real program had no test): with [interface] show_tab_title_bar = false the back arrow under the tabs is not drawn
cat > "$work/arrow_px.py" <<'PY'
import sys
d=open(sys.argv[1],'rb').read()
parts=d.split(b'\n',3)
w,h=map(int,parts[1].split()); px=parts[3]
n=0
for y in range(42,60):
    for x in range(318,336):
        r,g,b=px[(y*w+x)*3:(y*w+x)*3+3]
        if r>110 and g>110 and b>130: n+=1
print(n)
PY
for tb in true false; do
    vault="$work/titlebar_$tb"; rm -rf "$vault"; mkdir -p "$vault/.exhaust"
    printf '# Notes\n\nSome words here.\n' > "$vault/N.md"
    printf '[interface]\nshow_tab_title_bar = %s\n' "$tb" > "$vault/.exhaust/settings.ini"
    reset_state
    printf 'wait 1500\nshot %s/titlebar_%s.ppm\nquit\n' "$work" "$tb" > "$work/titlebar_$tb.script"
    EXHAUST_OPEN=N.md EXHAUST_SCRIPT="$work/titlebar_$tb.script" $lim "$exe" "$vault" >"$work/titlebar_$tb.log" 2>&1
done
px_on=$(python3 -I "$work/arrow_px.py" "$work/titlebar_true.ppm" 2>/dev/null); px_off=$(python3 -I "$work/arrow_px.py" "$work/titlebar_false.ppm" 2>/dev/null)
if [ -n "$px_on" ] && [ -n "$px_off" ] && [ "$px_on" -gt 8 ] && [ "$px_off" -eq 0 ]; then echo "ok: show_tab_title_bar = false hides the header under the tabs ($px_on pixels of the arrows with it, $px_off without)"; else echo "FAILED: show_tab_title_bar (arrow pixels with the bar $px_on, without $px_off)"; fail=1; fi
reset_state

# Ctrl+G (ISSUES 33, item 1: it was never pressed, the script's key could not send a modifier): the key opens the graph view in a tab
vault="$work/ctrl_g"; rm -rf "$vault"; mkdir -p "$vault"
printf '# Notes\n\nSome words here, see [[Other]].\n' > "$vault/N.md"; printf 'text\n' > "$vault/Other.md"
reset_state
printf 'wait 1500\nkey mod+g\nwait 1000\nquit\n' > "$work/ctrl_g.script"
EXHAUST_OPEN=N.md EXHAUST_SCRIPT="$work/ctrl_g.script" $lim "$exe" "$vault" >"$work/ctrl_g.log" 2>&1
if grep -q '^view = graph' "$(find "$work" -name session.ini | head -1)" 2>/dev/null; then echo "ok: Ctrl+G opens the graph view in a tab"; else echo "FAILED: Ctrl+G did not open the graph view"; fail=1; fi
reset_state

# The settings fill the pane and hide its tabs (ISSUES 133): with the settings open the pane has no tab strip (the note's tab, "N", is not drawn above the settings), and the
# Close settings button at the top of the list of pages closes the tab, so the session has no settings tab and the strip is drawn again
vault="$work/settings_pane"; rm -rf "$vault"; mkdir -p "$vault"
printf '# Hello\n\ntext\n' > "$vault/N.md"
reset_state
printf 'wait 1500\nshot %s/sp_a.ppm\nkey mod+comma\nwait 1200\nshot %s/sp_b.ppm\nmove 400 25\ndown 400 25\nup 400 25\nwait 800\nshot %s/sp_c.ppm\nquit\n' "$work" "$work" "$work" > "$work/settings_pane.script"
EXHAUST_OPEN=N.md EXHAUST_SCRIPT="$work/settings_pane.script" $lim "$exe" "$vault" >"$work/settings_pane.log" 2>&1
cat > "$work/strip_rows.py" <<'PY'
import sys
# 1 if the top of the middle pane (x 700, y 4) is the colour of the page and not the tab strip's: the strip of a pane is a darker band along its top, so it is 0 with a
# note open and 1 when the settings fill the pane (the pixel is the colour of the page 36 px lower)
d=open(sys.argv[1],'rb').read()
parts=d.split(b'\n',3)
w,h=map(int,parts[1].split()); px=parts[3]
def at(x,y): return px[(y*w+x)*3:(y*w+x)*3+3]
print(1 if at(700,4)==at(700,40) else 0)
PY
flat_a=$(python3 -I "$work/strip_rows.py" "$work/sp_a.ppm" 2>/dev/null); flat_b=$(python3 -I "$work/strip_rows.py" "$work/sp_b.ppm" 2>/dev/null); flat_c=$(python3 -I "$work/strip_rows.py" "$work/sp_c.ppm" 2>/dev/null)
if [ "$flat_a" = 0 ] && [ "$flat_b" = 1 ] && [ "$flat_c" = 0 ] && ! grep -q '^path = $' "$(find "$work" -name session.ini | head -1)"; then echo "ok: the settings fill the pane without its tab strip, and Close settings closes the tab and brings the strip back"; else echo "FAILED: the settings pane (strip before $flat_a, with the settings $flat_b, after closing $flat_c)"; fail=1; fi
reset_state

# The pointer over a ribbon button lights it, with no press (ISSUES 115 c), and a tooltip appears after the delay unless [interface] show_tooltips = false (115 b). The pixel at
# x 10, y 60 is inside the first ribbon button; the tooltip's grey box (colors.tooltip_background, #4b4c54 in the dark theme) is counted in the room below the pointer.
cat > "$work/hover_px.py" <<'PY'
import sys
def load(f):
    d=open(f,'rb').read(); parts=d.split(b'\n',3); w,h=map(int,parts[1].split()); return w,parts[3]
w,px=load(sys.argv[1])
def at(x,y): return tuple(px[(y*w+x)*3:(y*w+x)*3+3])
tip=sum(1 for y in range(70,130) for x in range(0,220) if at(x,y)==(75,76,84))
print(1 if at(10,60)!=at(2,60) else 0, tip)
PY
for tt in true false; do
    vault="$work/hover_$tt"; rm -rf "$vault"; mkdir -p "$vault/.exhaust"
    printf '# Notes\n\nSome words here.\n' > "$vault/N.md"
    printf '[interface]\nshow_tooltips = %s\ntooltip_delay_ms = 200\n' "$tt" > "$vault/.exhaust/settings.ini"
    reset_state
    printf 'wait 1500\nmove 300 300\nwait 200\nshot %s/hover_away_%s.ppm\nmove 20 60\nwait 900\nshot %s/hover_on_%s.ppm\nquit\n' "$work" "$tt" "$work" "$tt" > "$work/hover_$tt.script"
    EXHAUST_OPEN=N.md EXHAUST_SCRIPT="$work/hover_$tt.script" $lim "$exe" "$vault" >"$work/hover_$tt.log" 2>&1
done
lit_away=$(python3 -I "$work/hover_px.py" "$work/hover_away_true.ppm" 2>/dev/null); lit_on=$(python3 -I "$work/hover_px.py" "$work/hover_on_true.ppm" 2>/dev/null); lit_off=$(python3 -I "$work/hover_px.py" "$work/hover_on_false.ppm" 2>/dev/null)
tip_on=${lit_on#* }; tip_off=${lit_off#* }
if [ "${lit_away%% *}" = 0 ] && [ "${lit_on%% *}" = 1 ] && [ "${lit_off%% *}" = 1 ] && [ -n "$tip_on" ] && [ "$tip_on" -gt 200 ] && [ "$tip_off" = 0 ]; then echo "ok: a ribbon button under the pointer is lit, and its tooltip appears unless show_tooltips is false ($tip_on pixels of the box on, $tip_off off)"; else echo "FAILED: hover or tooltip setting (lit away/on/off: $lit_away / $lit_on / $lit_off)"; fail=1; fi
reset_state

# Reading mode keeps its scroll position (ISSUES 120 i): a long note is scrolled with the wheel in reading mode, the session records it as the tab's reading_scroll, and after a
# restart (the state is not reset between the two runs) the page is at the same place, so the session written at its end holds about the same number
vault="$work/reading_scroll"; rm -rf "$vault"; mkdir -p "$vault/.exhaust"
printf '[editor]\ndefault_view = reading\n' > "$vault/.exhaust/settings.ini"
python3 -I -c "
print('# Long note\n')
for i in range(1,160): print('Paragraph %d: some words to fill the line and a few more words after them.\n' % i)
" > "$vault/Long.md"
reset_state
printf 'wait 1500\nwheel 700 400 -15\nwait 400\nwheel 700 400 -15\nwait 400\nwheel 700 400 -15\nwait 1500\nquit\n' > "$work/rscroll_a.script"
EXHAUST_OPEN=Long.md EXHAUST_SCRIPT="$work/rscroll_a.script" $lim "$exe" "$vault" >"$work/rscroll_a.log" 2>&1
sess=$(find "$work" -name session.ini | head -1)
first=$(sed -n 's/^reading_scroll = \([0-9.]*\).*/\1/p' "$sess" 2>/dev/null | head -1)
printf 'wait 2000\nquit\n' > "$work/rscroll_b.script"
EXHAUST_OPEN=Long.md EXHAUST_SCRIPT="$work/rscroll_b.script" $lim "$exe" "$vault" >"$work/rscroll_b.log" 2>&1
second=$(sed -n 's/^reading_scroll = \([0-9.]*\).*/\1/p' "$(find "$work" -name session.ini | head -1)" 2>/dev/null | head -1)
if [ -n "$first" ] && [ -n "$second" ] && python3 -I -c "import sys; a=float('$first'); b=float('$second'); sys.exit(0 if a > 100 and abs(a-b) < 20 else 1)"; then echo "ok: reading mode keeps its scroll position across a restart ($first, then $second)"; else echo "FAILED: reading scroll (first '$first', after the restart '$second')"; fail=1; fi
reset_state

# The main window's place and size are kept (ISSUES 52): the first run records the window in the session (`placed = true`); a session that says 900 by 640 opens the window
# at that size the next time (the picture a `shot` writes is the window's size)
vault="$work/win_place"; rm -rf "$vault"; mkdir -p "$vault"
printf 'Hello\n' > "$vault/Home.md"
reset_state
printf 'wait 800\nquit\n' > "$work/win_a.script"
EXHAUST_OPEN=Home.md EXHAUST_SCRIPT="$work/win_a.script" $lim "$exe" "$vault" >"$work/win_a.log" 2>&1
sess=$(find "$work" -name session.ini | head -1)
if [ -n "$sess" ] && grep -q '^placed = true' "$sess"; then
    python3 -I -c "
import sys,re
p=sys.argv[1]; t=open(p).read()
t=re.sub(r'(\[window\.[0-9]+\]\nmain = true\n(?:[a-z]+ = [^\n]*\n)*?)width = [0-9]+\nheight = [0-9]+', lambda m: m.group(1)+'width = 900\nheight = 640', t, count=1)
open(p,'w').write(t)" "$sess"
    printf 'wait 800\nshot %s/win_b.ppm\nquit\n' "$work" > "$work/win_b.script"
    EXHAUST_OPEN=Home.md EXHAUST_SCRIPT="$work/win_b.script" $lim "$exe" "$vault" >"$work/win_b.log" 2>&1
    size=$(head -c 40 "$work/win_b.ppm" 2>/dev/null | sed -n 2p)
else size="(no placed window in the session)"; fi
if [ "$size" = "900 640" ]; then echo "ok: the main window opens at the size the session recorded"; else echo "FAILED: the main window's size from the session (got '$size')"; fail=1; fi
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
