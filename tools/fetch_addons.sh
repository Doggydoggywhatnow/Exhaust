#!/bin/sh
# Fetches the PDFium add-on library (R1) from the pinned upstream release and checks it against tools/addons.sha256.
# Usage: tools/fetch_addons.sh <linux-x64|mac-arm64|win-x64> <destination folder>
# The destination gets the library (libpdfium.so, libpdfium.dylib or pdfium.dll) and the licence files that come with the release.
# PDFium is built by the release's maker without V8 and without XFA (the "pdfium-<platform>" files, not "pdfium-v8-<platform>"): no script engine at all.
set -e
plat="$1"; dest="$2"
[ -n "$plat" ] && [ -n "$dest" ] || { echo "usage: fetch_addons.sh <linux-x64|mac-arm64|win-x64> <destination>"; exit 2; }
here=$(cd "$(dirname "$0")" && pwd)
tag="chromium/8149"                                   # pinned: pdfium-binaries by bblanchon, a build of upstream PDFium (docs/formats.md, *The add-on package*)
file="pdfium-$plat.tgz"
url="https://github.com/bblanchon/pdfium-binaries/releases/download/chromium%2F8149/$file"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
if ! curl -fL --retry 3 --retry-delay 5 -o "$tmp/$file" "$url"; then
    # The first run of this script (R1) was a 404: the tag and the file name were written without being able to look at the releases. Say what is there.
    echo "::error::could not download $url"
    echo "The newest releases of bblanchon/pdfium-binaries and their files (pick the tag and the name from this list):"
    curl -fsSL ${GITHUB_TOKEN:+-H "Authorization: Bearer $GITHUB_TOKEN"} "https://api.github.com/repos/bblanchon/pdfium-binaries/releases?per_page=6" | python3 -c "
import json,sys
for r in json.load(sys.stdin):
    print(' ', r['tag_name'], '->', ', '.join(a['name'] for a in r['assets'] if 'v8' not in a['name'])[:600])
" || true
    exit 1
fi
if command -v sha256sum >/dev/null 2>&1; then sum=$(sha256sum "$tmp/$file" | cut -d' ' -f1); else sum=$(shasum -a 256 "$tmp/$file" | cut -d' ' -f1); fi
want=$(grep -v '^#' "$here/addons.sha256" | awk -v f="$file" '$2 == f { print $1 }')
if [ -z "$want" ]; then
    echo "::warning::$file ($tag) is not pinned yet: $sum  $file  (add this line to tools/addons.sha256)"
elif [ "$want" != "$sum" ]; then
    echo "::error::$file ($tag) does not match tools/addons.sha256: wanted $want, got $sum"
    exit 1
else
    echo "$file ($tag) matches tools/addons.sha256"
fi
mkdir -p "$dest/extract" "$dest"
tar -xzf "$tmp/$file" -C "$dest/extract"
case "$plat" in
    linux-x64) cp "$dest/extract/lib/libpdfium.so" "$dest/" ;;
    mac-arm64) cp "$dest/extract/lib/libpdfium.dylib" "$dest/" ;;
    win-x64) cp "$dest/extract/bin/pdfium.dll" "$dest/" ;;
esac
cp "$dest/extract/LICENSE" "$dest/PDFIUM-LICENSE" 2>/dev/null || true
[ -d "$dest/extract/licenses" ] && cp -r "$dest/extract/licenses" "$dest/PDFIUM-licenses" || true
cp "$dest/extract/VERSION" "$dest/PDFIUM-VERSION" 2>/dev/null || true
rm -rf "$dest/extract"
ls -la "$dest"
