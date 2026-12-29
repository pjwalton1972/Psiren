#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Pete Walton
# Makes only the Spectrum's processor, for tests/corez80: build.sh OUT
set -e
cd "$(dirname "$0")"
python3 ../../system/zx/makez80.py > "$1.S"
cat > "$1.first.S" <<'S'
        .arm
        .global _start, zxIn, zxOut
_start: b       zxRun
        .word   zxTable
zxIn:   ldr     r2, =0x4000             @ something that says it was asked, and what for
        str     r1, [r2]
        eor     r0, r1, r1, lsr #8
        eor     r0, r0, #0x5A
        and     r0, r0, #255
        mov     r1, #99                 @ and spoils whatever it may
        mov     r2, #99
        mov     r3, #99
        mov     r12, #99
        bx      lr
zxOut:  ldr     r3, =0x4000
        str     r1, [r3]
        str     r2, [r3, #4]
        mov     r12, #99
        mov     r1, #99
        mov     r2, #99
        bx      lr
        .ltorg
S
arm-none-eabi-gcc -march=armv4t -nostdlib -Wl,-Ttext=0x10000 -o "$1.elf" "$1.first.S" "$1.S"
arm-none-eabi-objcopy -O binary "$1.elf" "$1"
