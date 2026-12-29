#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Pete Walton
# The website, with Psiren itself in one of its pages: build.sh KILOBYTE_POCKET OUT makes the whole website, and OUT/one.html, which is the page that it's
# tried on in a single file. KILOBYTE_POCKET is that emulator's source. Needs Emscripten (Debian's will do).
set -e
K=$(cd "$1" && pwd); mkdir -p "$2"; O=$(cd "$2" && pwd)
cd "$(dirname "$0")"
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
em++ -std=c++20 -O3 -fno-exceptions -fno-rtti -I"$K/core" psiren.cpp ../system/disks.cpp ../system/fat.cpp "$K/core/psion5mx.cpp" "$K/core/arm.cpp" "$K/core/cfcard.cpp" \
    -s ALLOW_MEMORY_GROWTH=1 -s INITIAL_MEMORY=134217728 -s MODULARIZE=1 -s EXPORT_NAME=makePsion -s ENVIRONMENT=web -s FILESYSTEM=0 \
    -s EXPORTED_FUNCTIONS=_malloc,_free -s EXPORTED_RUNTIME_METHODS=HEAPU8,HEAP16,stringToUTF8,UTF8ToString -o "$O/psion.js"
# What Psiren Studio has of Psiren itself.
em++ -std=c++20 -O2 -fno-exceptions -fno-rtti studio.cpp ../system/kit.cpp ../system/ui.cpp ../system/editor.cpp ../system/calendar.cpp ../system/alarms.cpp ../system/pascal/compiler.cpp \
    -s ALLOW_MEMORY_GROWTH=1 -s MODULARIZE=1 -s EXPORT_NAME=makeStudio -s ENVIRONMENT=web -s FILESYSTEM=0 -s TOTAL_STACK=1048576 \
    -s EXPORTED_FUNCTIONS=_malloc,_free -s EXPORTED_RUNTIME_METHODS=HEAPU8,UTF8ToString -o "$O/studiocore.js"
g++ -O2 -std=c++20 -o "$T/makecard" ../system/makecard.cpp ../pc/drives.cpp ../pc/pcdisk.cpp
printf 1 > "$T/x"
"$T/makecard" ../assets/freedos.img "$T/x" "$T/x" 24 "$T/card.img" $(for f in ../assets/stories/*; do echo "STORIES=$f"; done)
gzip -9 -n -c "$T/card.img" > "$O/card.bin"
gzip -9 -n -c ../assets/psiren.img > "$O/psiren.bin"
python3 site.py "$O"
for f in studio.html studio.css studio.js handbook.js run.html; do cp $f "$O/"; done
python3 single.py "$O"
ls -l "$O"
