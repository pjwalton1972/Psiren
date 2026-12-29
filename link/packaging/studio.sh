#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Pete Walton
# Puts Psiren Studio into Link, before Link's made: studio.sh KILOBYTE_POCKET (that emulator's source). Needs Emscripten.
set -e
K=$(cd "$1" && pwd)
cd "$(dirname "$0")/../.."
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
sh web/build.sh "$K" "$T/site" > /dev/null
S=link/studio
find $S -mindepth 1 ! -name note.txt -delete
mkdir -p $S/fonts
for f in studio.html studio.css studio.js handbook.js studiocore.js studiocore.wasm run.html page.js psion.js psion.wasm psiren.bin site.css psiren.css icon.svg fonts/plex-500.woff2 fonts/plex-600.woff2 fonts/plex-700.woff2; do cp "$T/site/$f" "$S/$f"; done
# A card with only DOS on it, as there's no need of the adventures.
g++ -O2 -std=c++20 -o "$T/makecard" system/makecard.cpp pc/drives.cpp pc/pcdisk.cpp
printf 1 > "$T/x"
"$T/makecard" assets/freedos.img "$T/x" "$T/x" 24 "$T/card.img"
gzip -9 -n -c "$T/card.img" > $S/card.bin
du -sh $S
