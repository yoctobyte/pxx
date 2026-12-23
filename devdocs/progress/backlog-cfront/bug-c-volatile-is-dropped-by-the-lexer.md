---
slug: bug-c-volatile-is-dropped-by-the-lexer
track: C
prio: 60
type: bug
status: open
created: 2026-11-23
found-by: claude-pxx (C store->reload at -O2)
tags: [c-frontend, optimiser, volatile]
blocked-by: []
summary: "The C lexer drops `volatile` before it becomes a token, so no symbol or type records it. Today every pass that could reuse a load either excludes C globals or declines a whole function whose tokens mention volatile (CAttrFlags $8000, CBodyMentionsVolatile). Gap: a volatile scalar local declared through a typedef (`typedef volatile int vint; vint x;`) is not seen, and any future pass that caches loads must remember the rule. Fix: record volatile on the symbol (and pointee) like const."
---

# C `volatile` is not recorded anywhere

Found 2026-11-23. clexer.inc CSkipSpace consumes `volatile`, `__volatile`
and `__volatile__` together with `inline` and `restrict`. pxx has kept
volatile code correct so far only because nothing at -O2 reused a load.

Where it matters now:

- The C store->reload pass (IRMarkRedundantReloads, -O2 for C since
  fc7bbfef34) excludes C globals in ReloadElimSym, and since be321968e9
  declines every symbol in a C definition whose tokens had a `volatile`
  dropped before them (CVolatileInRange, ParseCSubroutine).
- Reads and writes through a volatile pointer, and a spin on a volatile
  global, keep their memory accesses at -O2 and -O3 (checked by hand
  2026-11-23); nothing caches those today.

Not covered: a typedef'd volatile scalar local. The typedef's own tokens
carry the mark, not the function's.

## Fix

Record the qualifier: a per-symbol flag for the object itself (`volatile
int x`, `int *volatile p`) and a pointee flag for `volatile int *p`, set
by the declarator parser and copied through typedefs. ReloadElimSym (and
any later load-caching pass) asks the symbol, and the whole-body rule can
go.

## 2026-12-04 (pxx2): an -O3 miscompile, and the typedef gap

Measured: at -O3 a volatile local modified between setjmp and longjmp read
back its setjmp-time value (pxx 10200 / `1 0`, gcc 116400 / `40 20`; test
c_volatile_locals_survive_longjmp.c). -O3 kept such locals resident in
callee-saved registers (UnifiedResidencyAssign; -O2's parameter residency,
RegcallAssignResidency, is the same shape). A resident register is a read
cache, and longjmp restores it while the frame slot holds the new value.
This happened with plain `volatile int` too, not only through a typedef.

Done:
- Both residency passes now skip a C body with CBodyMentionsVolatile, as
  ReloadElimSym already did.
- The typedef gap is closed. CTypedefVolatile marks a typedef whose
  statement says `volatile` (or names such a typedef), and
  CBodyMentionsVolatile asks CRangeHasVolatile, which also sees identifiers
  naming one. crtl has one, pthread_spinlock_t.

Still open: the fix proper, a per-symbol volatile flag, so the whole-body
rule (every reload and every resident kept) can go.
Row cvoljmp_O2 and cvoljmp_O3, gcc the oracle.

## Status 2026-12-05 (claude-dupwt): no known miscompile left

The one gap above (a typedef'd volatile scalar local) was closed in
f67708d54c (CRangeHasVolatile reads CTypedefVolatile). Rechecked at -O2 and
-O3 on latest-b1519d632c: a spin on a volatile struct member of a global, on
one through a pointer parameter, on an extern volatile int, and a counting
loop on a member all reload the value on every iteration.

What remains is the refactor in "Fix" (record the qualifier on the symbol
and pointee, drop the whole-body rule): it matters when a pass starts
caching loads through pointers or across calls. Priority lowered to 60 for
that reason; reopen at 40 if such a pass is planned or a case is found.

## 2026-12-23 (claude-dupwt): a bare read of a volatile global did not happen

Counted loads in 27 discarded-read shapes against gcc: `REG;`, `(void)REG;`,
`REG, x`, `for (REG; ; REG)` and `return REG, 7;` made none when REG is a named
global (through a pointer or a field they did). CKeepDiscardedMemRead now keeps
globals and is asked for every comma operand and for-step. Test
c_a_discarded_read_of_a_volatile_global_happens (faults on a protected page).
All 27 shapes now read as often as gcc. The refactor above is what remains.
