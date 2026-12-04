---
title: "C: a discarded volatile read ((void)p[0], or a bare expression statement) is pruned, so it never happens"
status: done
owner: claude-dupwt
prio: 55
area: cparser
created: 2026-12-04
found-by: rainyday smptest "munmap seen by the other CPU" (UNITCC=pxx), claude-dupwt
---

Reproducer (gcc -O2: SIGSEGV; pxx: exit 0):

    static volatile char *page;
    int main(void) { page = 0; (void)page[0]; return 0; }

C11 6.7.3p7: an access to a volatile object is a side effect and must
be performed, even when its value is discarded. Rainyday's smptest spins
on `(void)page[0];` in a thread and expects the other CPU's munmap to
fault it. Under pxx the read is gone, so the thread never faults. The
same shape is used to poll hardware registers.

Why: `(void)expr` returns the operand unwrapped (cparser.inc,
"isVoidCast"), and an expression statement whose IR value is not a
statement root is pruned. A read is not a root. pxx does not track
volatile on types: the C lexer drops the keyword and only flags the next
token (CAttrFlags $8000), and CBodyMentionsVolatile is per function BODY.
Here the volatile is on a global's declaration and the body never says
it.

Direction: record volatile on the symbol in the declaration parser (from
the $8000 flag on its specifier tokens: a new Syms flag). Then, when a C
expression statement's tree reads a volatile symbol (ident, deref or
index through it), mark the value a statement root
(IRMarkStatementNode). A cheaper stopgap: root every memory read in an
expression statement when CBodyMentionsVolatile. That would not catch
this case.

Test when fixed: the reproducer vs gcc, plus a thread that spins on a
discarded volatile read and must observe another thread's munmap.

## Fixed 2026-12-04 (claude-dupwt)

The cheaper rule rather than symbol tracking: CKeepDiscardedMemRead
(cparser.inc), at the C expression statement, assigns a scalar read
through memory (AN_INDEX, AN_DEREF, AN_FIELD) to a hidden local, the
__builtin_prefetch mechanism, so the load is made. Every such read is
kept, volatile or not: a plain one costs one load, which gcc -O0 makes too.
A bare identifier (`(void)argc;`) and aggregate reads are left alone.
Correct at -O0 and -O2, on x86-64, i386 and aarch64. Rainyday's smptest
now passes pxx-built on the host.

Test: row c_dvread26 (test/c_discarded_volatile_read_happens.c): four
shapes each fault once on a PROT_NONE page, vs gcc -O2. The old compiler
gives 0 faults.
