// An aarch64 .S linked by pxx --link with test/c_link_a64_asm.c: each
// routine needs one of the relocations hand-written code uses, resolved
// by the linker (the target is in another section or object).
// feature-aarch64-kernel-mode-codegen
        .text
        .globl  asm_counter_page
asm_counter_page:                       // adrp + add :lo12: (another object's data)
        adrp    x1, counter
        add     x1, x1, :lo12:counter
        ldr     w0, [x1]
        ret

        .globl  asm_load_lo12
asm_load_lo12:                          // adrp + ldr/ldrh/ldrb :lo12:
        adrp    x1, words
        ldr     x0, [x1, #:lo12:words]
        adrp    x2, halves
        ldrh    w3, [x2, #:lo12:halves]
        add     x0, x0, x3
        adrp    x2, bytes
        ldrb    w3, [x2, #:lo12:bytes]
        add     x0, x0, x3
        ret

        .globl  asm_literal
asm_literal:                            // ldr (literal) of a pool in .rodata.lits
        ldr     x0, far_value
        ret

        .globl  asm_branches
asm_branches:                           // cbz / tbz / b.cond to another section
        cbz     x0, asm_zero
        tbnz    x0, #0, asm_odd
        cmp     x0, #100
        b.hi    asm_big
        mov     x0, #2
        ret

        .globl  asm_adr_tail
asm_adr_tail:                           // adr of a label in .rodata.lits
        adr     x0, far_value
        ldr     x0, [x0]
        b       c_add_one               // JUMP26 into the C object

        .section .text.far, "ax"
asm_zero:
        mov     x0, #10
        ret
asm_odd:
        mov     x0, #11
        ret
asm_big:
        mov     x0, #12
        ret

        .section .rodata.lits, "a"
        .balign 8
far_value:
        .xword  0x123456789
        .word   asm_counter_page - .    // PREL32

        .data
        .balign 8
words:  .xword  1000
halves: .hword  200
bytes:  .byte   30
