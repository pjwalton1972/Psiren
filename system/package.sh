#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Pete Walton
# Psiren for a real 5mx, from ../assets/psiren.img, which build.sh makes: package.sh OUT puts there a zip for someone to put on a card, and a note of
# when it was made and its SHA-256, which is how Psiren Link knows that there's a newer one. It needs gcc-arm-none-eabi.
set -e
mkdir -p "$1"; out=$(cd "$1" && pwd)
cd "$(dirname "$0")"
in=$(mktemp -d); trap 'rm -rf "$in"' EXIT
python3 makeepoc.py ../assets/psiren.img "$in"
g++ -O2 -std=c++20 -o "$in.makecard" makecard.cpp ../pc/drives.cpp ../pc/pcdisk.cpp
"$in.makecard" ../assets/freedos.img "$in/PSIREN.EXE" "$in/PSIREN.LDD" 10 "$in/Psiren card.img" $(for f in ../assets/stories/*; do echo "STORIES=$f"; done)
mkdir "$in/STORIES"; cp ../assets/stories/* "$in/STORIES/"
rm "$in.makecard"
cp card/* "$in/"
made=$(python3 -c "import re, sys; print(re.search(rb'KBBUILT (\d{4}-\d\d-\d\d \d\d:\d\d)\0', open(sys.argv[1], 'rb').read())[1].decode())" ../assets/psiren.img)
rm -f "$out/Psiren-for-5mx.zip"
(cd "$in" && zip -q -r -X "$out/Psiren-for-5mx.zip" *)
echo "$made $(sha256sum "$out/Psiren-for-5mx.zip" | cut -d' ' -f1)" > "$out/Psiren-for-5mx.txt"
# And for an emulator, which starts it from memory: the system itself, what makes its card, the games, and whose everything is.
rm -f "$out/Psiren-for-emulators.zip"
(cd ../assets && zip -q -r -X "$out/Psiren-for-emulators.zip" psiren.img freedos.img stories NOTICES.txt)
