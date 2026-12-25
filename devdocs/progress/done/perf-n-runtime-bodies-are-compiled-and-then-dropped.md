---
slug: perf-n-runtime-bodies-are-compiled-and-then-dropped
title: Two thirds of the Nil Python runtime is compiled for every program and then dropped
track: N
type: perf
prio: 50
status: done
owner:
created: 2026-12-25
found-by: pxx nilpy
tags: [nilpy, compile-time]
blocked-by:
summary: "`print(1)` takes 6.3 s of CPU to compile; 1779 of 2801 routine bodies are parsed, lowered and emitted and then removed by the dead-code pass."
---

`--dce-report` on `print(1)` (2026-12-25): 2801 bodies, 1022 live, 1779 dropped
(1.3 of 2.1 MB of code). By callgrind on an FPC build, parsing and compiling the
units is 73% of the run; it grew with pylib.pas (27210 lines on 22 December,
37653 now): 4.75 s then, 6.3 s now.

Ideas, cheapest first:
- register a body's tokens at its header and compile it when a live body or the
  program first refers to it (what PyDrainGenFactories does for one kind);
  `initialization` sections, VMT and RTTI slots, and names the compiler looks up
  with FindProc are the roots;
- keep the lexed tokens of the runtime units between runs.

The dead-code pass itself was a quarter of the run and no longer is
(DceRangesBefore, dce.inc).

## Fixed

commit PENDING-COMMIT. LazyPark / LazyDrain (pasparser_proc.inc): the plain
routines of pylib, pyeval, promocore and pypal are parked and compiled at the end
of the program, when something compiled names them. `print(1)`: 5.5 s to 4.5 s
of CPU, a 40-line program 5.7 s to 3.6 s. Not parked: what a CALL has to know
is read off the body, so a routine that takes or returns an object is compiled at
once (parked, it saved another 1.2 s and `xs *= 2` freed the list), and so is a
short scalar one that may be put in line. `tools/nilpy_lazy_same.py COMPILER
FILE..` compares the code of every routine with that of PXXDBG=n.eager. PXXDBG=n.eager compiles them all, n.lazy names those compiled. Methods are
still compiled always (about 200 dead bodies left).

## Log
- 2026-12-25 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
