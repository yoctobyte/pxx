// aarch64 .S through pxx's GNU as front end: what a kernel's boot and entry
// code use. tools/check_gas_a64.sh compares every section and relocation
// with clang's object. feature-aarch64-kernel-mode-codegen
#define FRAME (38 * 8)
#define MAIR_VALUE 0x000000000044ff04
        .arch armv8-a
        .macro ENTRY kind, target
        .balign 128
        sub     sp, sp, #FRAME
        stp     x0, x1, [sp, #16]
        mov     x0, #\kind
        b       \target
        .endm

        .section .head.text, "ax"
        .globl  _start
_start:
        mrs     x0, currentel
        ubfx    x0, x0, #2, #2
        cmp     x0, #2
        b.ne    1f
        mrs     x1, mdcr_el2
        msr     sctlr_el1, x1
1:      adrp    x1, boot_stack
        add     x1, x1, :lo12:boot_stack
        mov     sp, x1
        ldr     x2, [x1, #:lo12:boot_stack]
        ldr     x0, =MAIR_VALUE
        ldr     x3, =MAIR_VALUE
        ldr     x4, =kernel_main
        ldr     x5, =0x1234
        add     x6, x0, #0x4000
        bic     x0, x0, #0xfff
        orr     w2, w2, w5, lsl #1
        ldrb    w3, [x0, x4]
        adr     x7, lit
        ldr     w8, lit
        cbz     x0, 2f
        tbnz    x1, #3, 2f
        bl      kernel_main
        blr     x4
2:      wfi
        b       2b
lit:    .word   0x11223344
        .ltorg

        .text
        .globl  vectors
        .balign 2048
vectors:
        ENTRY   0, from_kernel
        ENTRY   1, from_kernel
from_kernel:
        b       vectors + (. - vectors)
        ret

        .section .rodata
table:  .xword  _start
        .word   vectors - .
        .hword  5
        .align  3
        .quad   table

        .bss
        .balign 16
boot_stack:
        .skip   4096
