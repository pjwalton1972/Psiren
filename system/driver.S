@ SPDX-License-Identifier: GPL-3.0-or-later
@ Copyright (C) 2026 Pete Walton
@ PSIREN.LDD: EPOC takes this for a device driver, and calls it in supervisor mode to make the device.
@ Instead it takes the machine over, puts what follows it (made by build.sh) at the address it's linked
@ for and starts it. Nothing here knows where it is, or which version of EPOC this is.
@ How: real memory is added to EPOC's own page tables, uncached and at their real
@ addresses. What follows is copied to somewhere there that nobody we still need is using, and with it the
@ last few instructions, which leave EPOC's page tables behind and unpack it to where it goes. It's packed
@ (as a block of LZ4) as EPOC won't load a driver of much more than 3 MB.
        .equ    TARGET, 0xC0020000
        .equ    TABLE, 0xC001C000               @ our own page table, while it's being unpacked
        .equ    KERNEL, 0x40000000              @ EPOC's own data: 0x14 along is where its page table is
        .text
        .arm
        .global _start, create
_start: mov     r0, #0                          @ loaded, or being got rid of
        bx      lr

create: stmfd   sp!, {r4-r11, lr}
        mrs     r11, cpsr
        and     r0, r11, #0x1F                  @ not user mode, or there's no point
        cmp     r0, #0x10
        beq     refuse
        mrc     p15, 0, r0, c0, c0, 0           @ an ARM710T
        ldr     r1, =0xFFF0
        and     r0, r0, r1
        ldr     r1, =0x7100
        cmp     r0, r1
        bne     refuse
        orr     r0, r11, #0xC0
        msr     cpsr_c, r0
        mov     r0, #KERNEL
        ldr     r4, [r0, #0x14]                 @ the page table, by EPOC's address
        mvn     r0, #0
        mcr     p15, 0, r0, c3, c0, 0           @ and we may write to it
        mov     r0, #0xC00
        orr     r0, r0, #0x12
        orr     r0, r0, #0xC0000000
        add     r1, r4, #0x3000                 @ 0xC0000000's part, and 0xD0000000's: memory is in either or both
        add     r3, r1, #0x400
        mov     r2, #16                         @ megabytes
1:      str     r0, [r1], #4
        add     r0, r0, #0x10000000
        str     r0, [r3], #4
        sub     r0, r0, #0x0FF00000
        subs    r2, r2, #1
        bne     1b
        mov     r0, #0
        mcr     p15, 0, r0, c7, c7, 0
        mcr     p15, 0, r0, c8, c7, 0
        ldr     r0, [r4]                        @ (which waits for those to be written)

        @ r5 = DOS, r6 = its length and r7 = the pages for that and the end of this
        adr     r5, image
        ldr     r6, length
        add     r7, r6, #0x2000
        mov     r7, r7, lsr #12
        @ Somewhere for it: r8, which must be clear of what's being copied and of the page tables.
        ldr     r8, =0xC0800000                 @ (every 5mx has the first 8 MB in one piece: from as far up as it'll fit, down)
        sub     r8, r8, r7, lsl #12
        bic     r8, r8, #0xFF00
        bic     r8, r8, #0xFF
place:  mov     r9, r5                          @ DOS, wherever each page of it is
2:      mov     r0, r9
        bl      real
        bl      clash
        bcc     move
        add     r9, r9, #0x1000
        add     r0, r5, r6
        add     r0, r0, #0x1000
        cmp     r9, r0
        blo     2b
        adr     r0, create                      @ this, in case it's on a page before
        bl      real
        bl      clash
        bcc     move
        mov     r9, #0                          @ the page tables
3:      add     r0, r4, r9
        bl      real
        bl      clash
        bcc     move
        add     r9, r9, #0x1000
        cmp     r9, #0x4000
        blo     3b
        mov     r9, #0
4:      ldr     r0, [r4, r9]
        and     r1, r0, #3
        cmp     r1, #1
        bne     5f
        bl      clash
        bcc     move
5:      add     r9, r9, #4
        cmp     r9, #0x4000
        blo     4b

        mov     r0, r5
        mov     r1, r8
        add     r2, r5, r6
6:      ldr     r3, [r0], #4
        str     r3, [r1], #4
        cmp     r0, r2
        blo     6b
        mov     r9, r1
        adr     r0, last
        adr     r2, lastend
7:      ldr     r3, [r0], #4
        str     r3, [r1], #4
        cmp     r0, r2
        blo     7b
        mov     r0, #0
        mcr     p15, 0, r0, c7, c7, 0
        ldr     r1, =TARGET
        mov     pc, r9

move:   sub     r8, r8, #0x10000
        ldr     r0, =TARGET                     @ (it has to be above all of what it'll be when it's unpacked)
        ldr     r1, whole
        add     r0, r0, r1
        cmp     r8, r0
        bhs     place
        msr     cpsr_c, r11                     @ nowhere: can't happen
refuse: mov     r0, #0                          @ no device, so EPOC reports that it hasn't any memory
        ldmfd   sp!, {r4-r11, lr}
        bx      lr

@ r0, one of EPOC's addresses, to a real one (spoils r1 to r3)
real:   mov     r1, r0, lsr #20
        ldr     r1, [r4, r1, lsl #2]
        and     r2, r1, #3
        cmp     r2, #2
        beq     section
        bic     r1, r1, #0xFF
        bic     r1, r1, #0x300
        mov     r2, r0, lsl #12
        mov     r2, r2, lsr #24
        ldr     r1, [r1, r2, lsl #2]
        and     r2, r1, #3
        cmp     r2, #1
        mov     r2, #0x1000
        moveq   r2, #0x10000
        sub     r2, r2, #1
        bic     r1, r1, r2
        and     r0, r0, r2
        orr     r0, r0, r1
        mov     pc, lr
section:
        mov     r1, r1, lsr #20
        mov     r0, r0, lsl #12
        mov     r0, r0, lsr #12
        orr     r0, r0, r1, lsl #20
        mov     pc, lr

@ Carry clear if the page at r0 is in the r7 pages from r8.
clash:  sub     r0, r0, r8
        mov     r0, r0, asr #12
        cmp     r0, r7
        mov     pc, lr

@ This runs from the copy: r8 = what's packed, r6 = how long that is, r1 = where it goes
last:   mov     r0, #0x70                       @ no MMU or cache
        mcr     p15, 0, r0, c1, c0, 0
        mov     r0, r0
        mov     r0, r0
        mov     r0, #0
        mcr     p15, 0, r0, c7, c7, 0
        mcr     p15, 0, r0, c8, c7, 0
        add     r9, r8, r6                      @ exactly
        ldr     r0, =TABLE                      @ everything where it really is, with memory cached: it's much quicker
        mov     r2, #0
9:      mov     r3, r2, lsl #20
        orr     r3, r3, #0xC00
        orr     r3, r3, #0x012
        mov     r4, r2, lsr #8
        cmp     r4, #0xC
        orreq   r3, r3, #0x00C
        str     r3, [r0, r2, lsl #2]
        add     r2, r2, #1
        cmp     r2, #4096
        bne     9b
        mcr     p15, 0, r0, c2, c0, 0
        mov     r0, #1
        mcr     p15, 0, r0, c3, c0, 0
        mov     r0, #0x7D
        mcr     p15, 0, r0, c1, c0, 0
        mov     r0, r0
        mov     r0, r0
        mov     r2, r1                          @ r2 = where it's got to
token:  ldrb    r4, [r8], #1
        movs    r5, r4, lsr #4                  @ how many bytes that are as they are
        beq     3f
        cmp     r5, #15
        bne     2f
1:      ldrb    r3, [r8], #1
        add     r5, r5, r3
        cmp     r3, #255
        beq     1b
2:      ldrb    r3, [r8], #1
        strb    r3, [r2], #1
        subs    r5, r5, #1
        bne     2b
3:      cmp     r8, r9                          @ the last has only those
        bhs     5f
        ldrb    r3, [r8], #1                    @ and then some from before: how far back, and how many
        ldrb    r6, [r8], #1
        orr     r3, r3, r6, lsl #8
        sub     r7, r2, r3
        and     r5, r4, #15
        cmp     r5, #15
        add     r5, r5, #4
        bne     4f
1:      ldrb    r3, [r8], #1
        add     r5, r5, r3
        cmp     r3, #255
        beq     1b
4:      ldrb    r3, [r7], #1
        strb    r3, [r2], #1
        subs    r5, r5, #1
        bne     4b
        b       token
5:      ldr     r0, [r8, #-4]!                  @ (let what's been written get there)
        mov     r0, #0x70
        mcr     p15, 0, r0, c1, c0, 0
        mov     r0, r0
        mov     r0, r0
        mov     r0, #0
        mcr     p15, 0, r0, c7, c7, 0
        mcr     p15, 0, r0, c8, c7, 0
        mov     pc, r1
        .ltorg
lastend:
        .ltorg
        .global length, whole, image
length: .word   0                               @ packed, with nothing after it
whole:  .word   0                               @ and not
        .balign 4
image:
