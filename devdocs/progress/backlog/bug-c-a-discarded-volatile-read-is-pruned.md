---
title: "C: a discarded volatile read ((void)p[0], or a bare expression statement) is pruned, so it never happens"
status: backlog
owner: ""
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
