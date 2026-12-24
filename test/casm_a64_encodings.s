// AArch64 inline-asm encodings (compiler/casm_a64.inc), one per line, checked
// against llvm-mc by tools/check_casm_a64_encodings.sh. Every form dropbear's
// sntrup761.c uses is here, plus the rest of the supported set.
asr w10, w11, w12
asr x10, x11, x12
lsl w10, w10, w11
lsl x13, x14, x15
lsr w10, w11, w12
ror x10, x11, x12
asr w10, w11, #3
asr x10, x11, #63
lsl w10, w11, #31
lsl x10, x11, #1
lsr w10, w11, #31
lsr x10, x11, #63
ror w10, w11, #7
ror x10, x11, #40
sxth w10, w11
sxtb w10, w11
sxth x10, w11
sxtw x10, w11
uxth w10, w11
uxtb w10, w11
ubfx w10, w11, #15, #1
ubfx w10, w11, #0, #1
ubfx x10, x11, #0, #1
ubfx x10, x11, #32, #32
sbfx w10, w11, #15, #1
sbfx w10, w11, #0, #1
sbfx x10, x11, #0, #1
ubfiz w10, w11, #4, #8
sbfiz x10, x11, #3, #20
rbit w10, w11
rbit x10, x11
clz w10, w10
clz x10, x10
cls w10, w11
and w10, w10, #15
and w11, w11, #65535
and x10, x11, #0xff00ff00ff00ff00
and w10, w11, w12
orr w10, w11, #-65536
orr x10, x11, #0x5555555555555555
orr w10, w11, w12
eor w10, w11, #0x80000000
eor x10, x11, x12
ands w10, w11, #1
tst w11, #65535
tst x11, #0xfffffffffffffffe
tst w11, w12
add w10, w11, w12
add x10, x11, #4095
add w10, w11, w12, sxth
sub x10, x11, x12
sub w10, w11, #1
subs w10, w11, w12
adds x10, x11, #1
cmp w10, w11
cmp x10, x11
cmp w10, #0
cmp x10, #0
cmp w10, w11, sxth
cmp w10, w11, uxth
cmp x10, w11, sxtw
cmn w10, #5
cset w10, eq
cset w10, ne
cset w10, gt
cset x10, lt
csetm w10, eq
csetm w10, ne
csetm w10, gt
csetm w10, lt
csetm w10, le
csetm x10, le
csel w10, w11, w12, lt
csel x10, x10, x11, lt
csel x10, x11, x10, ge
csinc w10, w11, w12, ne
csinv x10, x11, x12, hs
csneg w10, w11, w12, mi
mov w10, w11
mov x10, x11
mov w10, #0
mov x10, #65535
neg w10, w11
neg x10, x11
mvn w10, w11
mul w10, w11, w12
mul x10, x11, x12
madd x10, x11, x12, x13
msub w10, w11, w12, w13
nop
// kernel set (casm_a64_sys.inc): system registers, PSTATE, barriers,
// maintenance, exceptions, hints, .inst, memory forms
mrs x10, sctlr_el1
msr sctlr_el1, x10
mrs x11, s3_0_c12_c12_0
msr s3_0_c12_c12_5, x12
mrs x10, currentel
mrs x10, mpidr_el1
mrs x10, cntvct_el0
mrs x10, cntfrq_el0
msr cntv_ctl_el0, x10
msr cntv_cval_el0, x10
mrs x10, esr_el1
mrs x10, far_el1
mrs x10, elr_el1
msr elr_el1, x10
mrs x10, spsr_el1
msr spsr_el1, x10
msr vbar_el1, x10
msr ttbr0_el1, x10
msr ttbr1_el1, x10
msr tcr_el1, x10
msr mair_el1, x10
mrs x10, par_el1
mrs x10, tpidr_el1
msr tpidr_el0, x10
mrs x10, daif
msr daif, x10
msr sp_el0, x10
mrs x10, id_aa64mmfr0_el1
mrs x10, ctr_el0
msr cpacr_el1, x10
msr hcr_el2, x10
mrs x10, icc_iar1_el1
msr icc_eoir1_el1, x10
msr icc_pmr_el1, x10
msr mdscr_el1, x10
msr daifset, #2
msr daifclr, #15
msr spsel, #1
isb
isb sy
dsb sy
dsb ish
dsb ishst
dsb nsh
dmb ish
dmb ishld
dmb oshst
tlbi vmalle1is
tlbi vmalle1
tlbi vae1, x10
tlbi vale1is, x11
tlbi aside1is, x12
tlbi vaae1is, x10
tlbi alle2
dc civac, x10
dc cvac, x11
dc ivac, x12
dc zva, x10
dc cvau, x10
ic iallu
ic ialluis
ic ivau, x10
at s1e1r, x10
at s1e0w, x11
eret
wfi
wfe
sev
sevl
yield
svc #0
svc #0x1234
hvc #0
smc #1
brk #1
hlt #0
ldr x10, [x11]
ldr x10, [x11, #8]
ldr w10, [x11, #4]
ldr x10, [sp, #16]
ldr x10, [x11, #-8]
ldr x10, [x11, #16]!
ldr x10, [x11], #16
str x10, [x11, #32760]
str w10, [x11]
str x10, [sp, #-16]!
ldrb w10, [x11, #3]
strb w10, [x11]
ldrh w10, [x11, #2]
strh w10, [x11, #-2]
ldur x10, [x11, #3]
stur w10, [x11, #-1]
ldtr x10, [x11]
sttr x10, [x11, #8]
ldtrb w10, [x11]
sttrb w10, [x11]
ldtrh w10, [x11, #2]
ldtr w10, [x11]
ldp x10, x11, [x12]
stp x10, x11, [x12, #16]
stp x29, x30, [sp, #-16]!
ldp x29, x30, [sp], #16
ldp w10, w11, [x12, #8]
ldp q0, q1, [x10]
stp q0, q1, [x10, #32]
stp q2, q3, [sp, #-32]!
ldp d8, d9, [sp, #16]
ldxr x10, [x11]
ldxr w10, [x11]
ldaxr x10, [x11]
stxr w12, x10, [x11]
stlxr w12, w10, [x11]
ldxrb w10, [x11]
stxrh w12, w10, [x11]
ldar x10, [x11]
stlr x10, [x11]
ldarb w10, [x11]
stlrh w10, [x11]
// ARMv8.1 LSE atomics
cas w1, w2, [x3]
casa x1, x2, [x3]
casl w4, w5, [sp]
casal x6, x7, [x8]
casb w1, w2, [x3]
casalh w1, w2, [x3]
swp w1, w2, [x3]
swpal x1, x2, [x3]
swplb w1, w2, [x3]
ldadd w1, w2, [x3]
ldaddal x1, x2, [x3]
ldadda w1, w2, [x3]
ldaddlh w1, w2, [x3]
ldclr x1, x2, [x3]
ldeorl w1, w2, [x3]
ldset x9, x10, [x11]
ldsetalb w1, w2, [x3]
ldsmax w1, w2, [x3]
ldsmin x1, x2, [x3]
ldumax w1, w2, [x3]
lduminal x1, x2, [x3]
stadd w1, [x3]
staddl x1, [x3]
stclrb w1, [x3]
steorlh w1, [x3]
stset x5, [x6]
stumin w1, [x3]
// feature-aarch64-kernel-mode-codegen: what Rainyday's aarch64 .S files use
ret
ret x1
br x2
blr x3
movz x0, #0x1234, lsl #16
movk x0, #0xbeef, lsl #48
movn w1, #7
movk w2, #1, lsl #16
mov x0, #0x10000
mov x0, #-2
mov w0, #0xffff0000
mov x0, #0xff00ff00ff00ff00
udiv x0, x1, x2
sdiv w3, w4, w5
add x1, x0, #0x4000
sub sp, sp, #304
add sp, sp, #16
add x29, sp, #0
mov sp, x0
mov x0, sp
add x2, sp, x3
bic x0, x0, x1
bic x0, x0, #0xfff
bics w1, w2, w3, lsl #4
orn x0, x1, x2
eon w0, w1, w2, ror #3
orr w2, w2, w5, lsl #1
and x0, x1, x2, lsr #12
eor x3, x4, x5, asr #63
strb w3, [x0, x4]
ldr x0, [x1, x2, lsl #3]
ldr w0, [x1, w2, uxtw #2]
ldrb w0, [x1, w2, sxtw]
str x5, [sp, x6]
hint #34
mrs x0, pmcr_el0
msr mdcr_el2, x1
