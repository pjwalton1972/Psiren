#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Pete Walton
# Makes Psiren, a system for the Psion Series 5mx (a home screen, notes and DOS): build.sh OUT. Needs arm-none-eabi-g++ with newlib and libstdc++.
set -e
cd "$(dirname "$0")"
python3 makecore.py > "$1.core.S"
python3 basic/makebasic.py "$1.basic.S" basic/calls.inc
python3 games/makegames.py > games/games.inc
python3 beeb/make6502.py > "$1.6502.S"
python3 zx/makez80.py > "$1.z80.S"
F="-march=armv4t -mtune=arm7tdmi -DI8088_FLAT -fno-exceptions -fno-rtti -fno-threadsafe-statics -ffunction-sections -fdata-sections -std=c++20 -Wall -Wextra"
# What isn't in a hurry is made small, in Thumb code, as there's 7 MB for everything. What is, is made fast.
FAST="stopped.cpp vdu.cpp hardware.cpp dos.cpp ui.cpp notes.cpp document.cpp editor.cpp calendar.cpp searching.cpp alarms.cpp work.cpp link.cpp stream.cpp call.cpp page.cpp zip.cpp words.cpp outlines.cpp spell.cpp picture.cpp pages.cpp preview.cpp pdfread.cpp lock.cpp book.cpp sheet.cpp graph.cpp sheetpages.cpp term.cpp screen.cpp ssh.cpp random.cpp tunnel.cpp monocypher/monocypher.c monocypher/monocypher-ed25519.c fat.cpp ../pc/i8088.cpp ../pc/lx200.cpp ../pc/uart.cpp ../pc/netcard.cpp ../pc/pppline.cpp ../pc/lx200_bios.cpp ../pc/lx200_graphics.cpp code.cpp pascal/runtime.cpp pascal/canvas.cpp opl/machine.cpp beeb/machine.cpp beeb/painter.cpp zx/machine.cpp story/level9art.cpp"
SMALL="main.cpp disks.cpp drives5mx.cpp programs.cpp games.cpp share.cpp linked.cpp connections.cpp diary.cpp contacts.cpp vcard.cpp sums.cpp buttons.cpp files.cpp passwords.cpp forms.cpp download.cpp post.cpp mail.cpp web.cpp secrets.cpp telnet.cpp bbc.cpp menus.cpp pascal.cpp kit.cpp graphfile.cpp bookfile.cpp pascal/compiler.cpp micro.cpp reader.cpp books.cpp ebook.cpp cards.cpp cardfile.cpp psionstore.cpp theirs.cpp finder.cpp psionfile.cpp speccy.cpp zx/z80.cpp zx/tape.cpp opl.cpp opl/compiler.cpp opl/base.cpp opl/draw.cpp tales.cpp story/story.cpp story/scott.cpp beeb/cpu6502.cpp"
# These are in a hurry too, but there's a lot of them.
BOTH="story/zmachine.cpp story/level9.cpp story/magnetic.cpp"
rm -rf "$1.o"; mkdir "$1.o"
one() { arm-none-eabi-g++ $F $1 -c "$2" -o "$3"; }
for f in $BOTH; do one "-marm -Os" $f "$1.o/$(echo ${f#../} | tr / _).o"; done
for f in $FAST; do one "-marm -O2" $f "$1.o/$(echo ${f#../} | tr / _).o" & [ $(($(jobs -p | wc -l) % 2)) = 1 ] || wait; done; wait
echo "extern const char BUILT[]; const char BUILT[] = \"KBBUILT $(date -u '+%Y-%m-%d %H:%M')\";" > "$1.o/built.cpp"; one "-mthumb -mthumb-interwork -Os" "$1.o/built.cpp" "$1.o/built.cpp.o"
for f in $SMALL; do one "-mthumb -mthumb-interwork -Os" $f "$1.o/$(echo ${f#../} | tr / _).o" & [ $(($(jobs -p | wc -l) % 2)) = 1 ] || wait; done; wait
arm-none-eabi-g++ $F -marm -nostartfiles -T link.ld -Wl,--gc-sections -Wl,--no-warn-rwx-segments -o "$1.elf" start.S bbc.S pascal/entry.S pascal/tick.S "$1.core.S" "$1.basic.S" "$1.6502.S" -Ibeeb -Wa,-Ibeeb beeb/roms.S "$1.z80.S" -Izx -Wa,-Izx zx/roms.S "$1.o"/*.o
arm-none-eabi-objcopy -O binary "$1.elf" "$1"
python3 -c "import sys, zlib; d = bytearray(open(sys.argv[1], 'rb').read()); assert d[4:12] == b'KBPOCKET' and len(d) % 4 == 0; import array, itertools; a = list(itertools.accumulate(array.array('I', bytes(d[24:])), initial=1)); d[16:20] = (a[-1] & 0xFFFFFFFF).to_bytes(4, 'little'); d[20:24] = (sum(a[1:]) & 0xFFFFFFFF).to_bytes(4, 'little'); d[12:16] = zlib.crc32(d[16:]).to_bytes(4, 'little'); open(sys.argv[1], 'wb').write(d)" "$1"
arm-none-eabi-size "$1.elf"
# What goes on the card: PSIREN.EXE and .LDD, and a card with FreeDOS and those on it.
python3 makeepoc.py "$1" "$1.files"
g++ -O2 -std=c++20 -o "$1.makecard" makecard.cpp ../pc/drives.cpp ../pc/pcdisk.cpp
"$1.makecard" ../assets/freedos.img "$1.files/PSIREN.EXE" "$1.files/PSIREN.LDD" 10 "$1.files/Psiren card.img"
# With "app" after OUT, it's the one that's released.
[ "$2" != app ] || cp "$1" ../assets/psiren.img
