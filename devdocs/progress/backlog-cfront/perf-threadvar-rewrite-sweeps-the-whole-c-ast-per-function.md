---
slug: perf-threadvar-rewrite-sweeps-the-whole-c-ast-per-function
track: C
prio: 35
type: perf
status: backlog
created: 2027-01-02
owner: claude-cxx (after the 2 Jan full run)
summary: "ThreadVarRewriteRange is 17.6% of llvm Attributor.cpp's compile: once any __thread is declared in an -c object, every CompileAST call sweeps the C unit's whole AST"
---

# The threadvar rewrite sweeps the whole C AST at every function

gprof of pxx (FPC -O2 -pg, claude/tlsimport) compiling llvm
lib/Transforms/IPO/Attributor.cpp, 2 Jan:

    17.57%  6.96 s  9077 calls  ThreadVarRewriteRange

ThreadVarRewriteRange (ir_codegen.inc) returns at once unless
`TlsUserUsed <> 0 or ElfTlsUsed`. In an `-c` object on x86-64,
CApplyThreadLocalStorage (cparser.inc, the EmitObjMode arm, since
ac091638d7 / 37dc0dfe2d, November) sets ElfTlsUsed for ANY `__thread`
declaration, an `extern` one from a libstdc++ header included. From then on
every CompileAST call scans [max(ASTArenaFloor, INLINE_AST_RESERVE) ..
ASTNodeCount). The C front end keeps the whole unit's AST, so each
function scans all of it: quadratic in the unit. 9077 calls at 0.77 ms.

Not from the TLS import of 2 Jan (4c3a9e74de): that is the executable arm.

## Possible fixes (not tried)

1. Scan only the tree CompileAST is about to compile (its subtree from
   `node`), not the arena range. Check every caller: cparser.inc 22872,
   22878, 23747, 35291, 35440 (initialisers, constructor blocks, function
   bodies). Nodes AllocNode makes during lowering are the volatile ones the
   comment in the routine is about: the new AN_TLSBASE nodes are made by the
   rewrite itself, and a subtree walk visits the IDENT before it changes.
2. Set ElfTlsUsed only when a TLS symbol is first REFERENCED (the C parser
   makes the AN_IDENT), not when it is declared. Cheaper, but it is the
   "rule at every site" shape the routine's comment warns against, unless
   it is one site (the ident lookup).
3. In the C front end, raise the arena floor once the unit is parsed, so
   the permanent part is swept once (the watermark logic already supports
   this). Needs a check that C lowering never recycles nodes below it.

Measure with the same unit: 37.7 s now (pxx-sec), expect about 31 s.

## The other entries

SysGetHeapStatus (3.7%) and FPC_MOD_CURRENCY (3.5%) have no caller in the
compiler's sources: gprof attributes time inside FPC's own memory manager
and string routines to neighbouring RTL symbols. The rest of the profile is
allocation and string traffic spread thin (SetLength, Move, string compare
and concat, each 2-4%).

## Checked 2 Jan (no code yet)

The C front end never raises ASTArenaFloor; it rolls the count back to the
floor at two sites only (cparser.inc, after a global initialiser's
CompileAST: around lines 22882 and 23748). So option 3 as written does not
apply. Banking ASTNodeCount between calls is unsafe: a rollback followed by
regrowth past the banked mark between two calls would leave fresh nodes
unswept (the silent 0-then-8 bug the routine's comment records). A safe
variant needs a rollback generation counter, which means touching every
rollback site, or the subtree walk of option 1, which must follow every
child slot an AST kind uses (ASTChildLeft/Right are not all of them, e.g.
AN_ASM payloads). Either way it needs its own gate plus a threadvar-heavy
check (the thread_local rows, rump's curlwp).
