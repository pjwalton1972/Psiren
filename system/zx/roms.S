// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
// The Spectrum's own ROM: see roms/WHOSE THIS IS.txt.
    .section .rodata.zxrom, "a"
    .global zxRom
    .balign 4
zxRom:  .incbin "roms/48.rom"
#ifdef __linux__
    .section .note.GNU-stack, "", %progbits
#endif
