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
