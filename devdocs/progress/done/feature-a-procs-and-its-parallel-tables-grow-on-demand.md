---
title: "Procs and its MAX_PROCS-sized parallel tables grow on demand"
status: done
owner: pxx2
prio: 30
type: feature
created: 2026-12-22
found-by: pxx2 (pxx self-hosting on NetBSD)
---

`Procs: array[0..MAX_PROCS-1] of TProc` (about 3 KB per entry) and the
tables sized by MAX_PROCS (MAX_PARAM_DEPTHS = MAX_PROCS * MAX_PROC_PARAMS,
ProcSweep*, Wasm*) are fixed BSS. Raising MAX_PROCS from 16384 to 65536
(27c6a9140c, needed by nlohmann/json units of 16384-20480 procs) grew the
compiler's BSS from 205.6 to 351.7 MB.

Measured cost: on NetBSD the default soft data limit is 256 MB, so the
self-hosted pxx does not exec ("not enough memory") until
`ulimit -d unlimited`. Minix/i386 will be tighter still. Every run also
maps the whole table.

Fix: make Procs a dynamic array grown in one place (where ProcCount is
incremented), and the parallel tables with it, as GlobFix and CTagChars
already are (feature-dynamic-compiler-tables). Watch for code that holds a
`var` reference or a `with Procs[i]` across a call that can add a proc,
because growing the array moves it. Acceptance: BSS back under 200 MB, the
fixedpoint holds, and json's unit-class_parser still compiles.

## Done 2026-12-22 (pxx2)

Procs is a dynamic array grown in EnsureProcCapacity with the other
per-proc tables. BSS 351.7 -> 158.3 MB; the fixedpoint holds; json
unit-class_parser (over 16384 procs) still compiles (414 s, 4.6 GB). The
other MAX_PROCS-sized tables (ProcSweep*, Wasm*, param depths) are left:
they are a few MB each.
