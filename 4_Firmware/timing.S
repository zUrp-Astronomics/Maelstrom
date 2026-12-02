/*
 * cam87 - timing critical loops.
 *
 * In GRIM's binary these routines are hand written assembly (not compiler
 * output): they are reproduced here instruction for instruction so that the
 * CCD / AD9826 / FT2232H timing is exactly the one of "cam87 v1.0.bin".
 *
 * GPIOA->ODR bits:  0 WR# (FT2232H FIFO write strobe)
 *                   1 CK1 (AD9826 CDSCLK1, reference sample)
 *                   2 CK2 (AD9826 CDSCLK2, data sample)
 *                   3 ACK (AD9826 ADCCLK, also selects high/low output byte)
 *                   4 S3  (EL7457 -> RG, reset gate)
 *                   5 S2  (EL7457 -> H2 and LH)
 *                   6 S1  (EL7457 -> H1)
 */
        .syntax unified
        .cpu cortex-m3
        .thumb
        .text

        .equ GPIOA_ODR, 0x4001080C

/* delay_loop(n): n * (subs, cmp, bne).  ~5 CPU cycles per turn (69 ns @72 MHz).
 * Same instruction pattern as the IAR generated delay loops of the original. */
        .global delay_loop
        .thumb_func
delay_loop:
1:      subs    r0, r0, #1
        cmp     r0, #0
        bne     1b
        bx      lr

/* hclock(n): n horizontal clock periods with reset gate, no ADC, no USB write.
 * (cam86: the "s2 off, no write pulse" pixel4 pattern / clearline) */
        .global hclock
        .thumb_func
        .balign 4
hclock:
        push    {r0, r1, r2, r3, r4}
        ldr     r1, =GPIOA_ODR
        mov.w   r2, #0x30               @ RG + H2
        mov.w   r3, #0x20               @ H2
        mov.w   r4, #0x40               @ H1
        mov     r0, r0
1:      str     r2, [r1]
        str     r3, [r1]
        subs    r0, r0, #1
        cmp     r0, #0
        str     r4, [r1]
        bne     1b
        pop     {r0, r1, r2, r3, r4}
        bx      lr
        .ltorg

/* pixel_dummy(n): n pixels converted by the AD9826 but NOT written to the FIFO
 * (WR# stays low). Used to flush the ADC pipeline before the real pixels. */
        .global pixel_dummy
        .thumb_func
        .balign 4
pixel_dummy:
        push    {r0, r1, r2, r3, r4, r5, r6}
        ldr     r1, =GPIOA_ODR
        mov.w   r2, #0x44               @ H1 + CK2
        mov.w   r3, #0x4c               @ H1 + CK2 + ACK
        mov.w   r4, #0x38               @ H2 + RG + ACK
        mov.w   r5, #0x22               @ H2 + CK1
        mov.w   r6, #0x40               @ H1
        mov     r0, r0
1:      str     r2, [r1]
        str     r3, [r1]
        str     r4, [r1]
        str     r5, [r1]
        subs    r0, r0, #1
        cmp     r0, #0
        str     r6, [r1]
        bne     1b
        pop     {r0, r1, r2, r3, r4, r5, r6}
        bx      lr
        .ltorg

/* pixel_read(n): n pixels, 2 bytes each pushed in the FT2232H FIFO
 * (a byte is latched on each falling edge of WR#). */
        .global pixel_read
        .thumb_func
        .balign 4
pixel_read:
        push    {r0, r1, r2, r3, r4, r5, r6}
        ldr     r1, =GPIOA_ODR
        mov.w   r2, #0x45               @ H1 + CK2          + WR#
        mov.w   r3, #0x4d               @ H1 + CK2 + ACK    + WR#
        mov.w   r4, #0x38               @ H2 + RG  + ACK      WR# low  -> byte 1
        mov.w   r5, #0x23               @ H2 + CK1          + WR#
        mov.w   r6, #0x40               @ H1                  WR# low  -> byte 2
        mov     r0, r0
1:      str     r2, [r1]
        str     r3, [r1]
        str     r4, [r1]
        str     r5, [r1]
        subs    r0, r0, #1
        cmp     r0, #0
        str     r6, [r1]
        bne     1b
        pop     {r0, r1, r2, r3, r4, r5, r6}
        bx      lr
        .ltorg

/* pixel_dummy_bin(n): same as pixel_dummy, followed by 3 extra H clocks without
 * reset: 4 sensor pixels are summed in the output node (horizontal binning). */
        .global pixel_dummy_bin
        .thumb_func
        .balign 4
pixel_dummy_bin:
        push    {r0, r1, r2, r3, r4, r5, r6, r7}
        ldr     r1, =GPIOA_ODR
        mov.w   r2, #0x44
        mov.w   r3, #0x4c
        mov.w   r4, #0x38
        mov.w   r5, #0x22
        mov.w   r6, #0x40
        mov.w   r7, #0x20
        mov     r0, r0
1:      str     r2, [r1]
        str     r3, [r1]
        str     r4, [r1]
        str     r5, [r1]
        subs    r0, r0, #1
        cmp     r0, #0
        str     r6, [r1]
        str     r7, [r1]
        str     r6, [r1]
        str     r7, [r1]
        str     r6, [r1]
        str     r7, [r1]
        str     r6, [r1]
        bne     1b
        pop     {r0, r1, r2, r3, r4, r5, r6, r7}
        bx      lr
        .ltorg

/* pixel_read_bin(n): binned pixels written to the FIFO. */
        .global pixel_read_bin
        .thumb_func
        .balign 4
pixel_read_bin:
        push    {r0, r1, r2, r3, r4, r5, r6, r7}
        ldr     r1, =GPIOA_ODR
        mov.w   r2, #0x45
        mov.w   r3, #0x4d
        mov.w   r4, #0x38
        mov.w   r5, #0x23
        mov.w   r6, #0x40
        mov.w   r7, #0x20
        mov     r0, r0
1:      str     r2, [r1]
        str     r3, [r1]
        str     r4, [r1]
        str     r5, [r1]
        subs    r0, r0, #1
        cmp     r0, #0
        str     r6, [r1]
        str     r7, [r1]
        str     r6, [r1]
        str     r7, [r1]
        str     r6, [r1]
        str     r7, [r1]
        str     r6, [r1]
        bne     1b
        pop     {r0, r1, r2, r3, r4, r5, r6, r7}
        bx      lr
        .ltorg
