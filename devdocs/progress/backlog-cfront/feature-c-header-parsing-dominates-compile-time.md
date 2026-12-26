---
slug: feature-c-header-parsing-dominates-compile-time
track: C
prio: 40
type: feature
status: backlog
created: 2026-11-15
found-by: claude-opus (toybox A2 measurement)
tags: [cfront, performance]
blocked-by: []
summary: "With --shared-runtime a toybox unit compiles in ~1.8 s CPU, and the headers alone take 1.54 s (toys.h: ~340 KB / 14k lines preprocessed). An empty C file takes 0.39 s in either mode, and that includes the Pascal runtime. So A2 (keep the Pascal runtime out of each shared-runtime object) would save at most ~0.3 s per unit, and the object already keeps only the ~1.4 KB it reaches. It was not built. The lever is the C preprocessor/parser speed over header text. Default mode (crtl impls compiled in): 4.3 s for the same headers. gcc: ~0.05 s."
---

# Header parsing dominates C compile time

Not profiled yet (perf is not permitted on plexus; needs another way to get a
profile).

## 2026-12-04 (claude-dupwt): profiled; the first half removed

perf is refused on plexus; callgrind on an FPC build (`fpc -g -gl`, it has a
symtab) and tools/pxxprof on a `-O2 -g` pxx build both work.

- 50% of a 20-header C compile was CFindMangledPascalProcAt: for EVERY C
  function it walked every proc and built `unit_pas_name` to compare. Every
  mangled name holds `_pas_`, so a name without it now returns at once (and
  the per-proc compare checks the length before building a string).
  20 headers: 2.05 s -> 1.17 s (--shared-runtime), 4.53 s -> 2.63 s
  (default). Rainyday sources against latest-61b00e17f7: threads.c 4.31 ->
  3.15 s, ptracetest.c 4.66 -> 3.22 s, usbhid.c 3.47 -> 2.34 s.
- What is left is flat (pxxprof: no routine above ~8% but IREmitNode). The
  big fixed cost is now the Pascal runtime units parsed from source on every
  compile: an EMPTY C file takes 0.86 s. Removing it needs a parsed-unit
  cache, a design change, not a hot spot.

## 2026-12-26 (pxx2): measured again, still flat

`#include <stdio.h> <stdlib.h> <string.h>` and a puts: 2.39 s with a
pxx-built -O2 compiler (0.65 s for an empty file); 1.57 s / 0.24 s with
the FPC build. pxxprof on the pxx build, the ~10600 samples in .text:
pxx's builtin runtime (allocator, string helpers; the "compiler.pas"
bucket) 21%, IREmitNodeBody 13%, AppendChar 6%, ThreadVarRewriteRange 5.5%
(it runs for every C program: crtl's own thread-locals set ElfTlsUsed, and
each statement sweeps the body's nodes), WriteMapFile 3.6%, CPReadLine 3%.
callgrind on the FPC build: the preprocessor 55% inclusive, with
CPAutoPullCrtlImpl (pulling crtl's implementations) under it. The 94% of
pxxprof samples outside .text are one address, a blocked syscall, not time.

No single lever. Candidates, each a few percent: a swept-up-to mark for
ThreadVarRewriteRange that survives per-statement rollback; a buffered
AppendChar in CPReadLine; skipping WriteMapFile when no map is asked for.

ThreadVarRewriteRange measured (hello.c, instrumented build): 1196 calls,
18.7M node visits. The C arena floor stays at 8192 while a unit's
functions accumulate (73k nodes by the end), so every CompileAST sweeps
everything since the floor: quadratic in the unit's size. Not changed: a
swept-up-to mark is only safe with a hook at every rollback site (twelve)
or a walk of the compiled tree alone, and a missed reference is a
thread-local read as a shared global, silently. Worth it only for big
units; ~2-3% here.
