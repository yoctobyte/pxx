---
slug: bug-c-gcc-4-8-5-gc-defaults-use-five-times-the-memory
title: "gcc 4.8.5 (built by pxx's gcc 4.7.4) uses 19 GB on gcc 14's insn-recog.cc unless its GC params are given"
track: C
prio: 40
type: bug
status: done
created: 2026-12-24
found-by: pxx2 (gcc 14 recipe OOM-killed twice at 32 GB)
owner: unassigned
summary: "g48r's cc1plus on gcc 14's preprocessed insn-recog.cc, -O2: 19 GB with the default GC params, 3.8 GB with --param ggc-min-expand=100 --param ggc-min-heapsize=131072. Those are the values its own heuristic computes: set_default_param_value gets (84,100) and (85,131072), and at the first ggc_collect param[84]=100, param[85]=131072 and the divisor constant is 100.0. Pinning heapsize alone changes nothing. Worked around in tools/nodisx/gcc14/build.sh (CXXFLAGS)."
---

Measured on seven (job memory 40 GB, 2 cores), same .ii, same binary:

| run | peak RSS | time |
|---|---|---|
| plain -O2 | 19.0 GB | 483 s |
| --param ggc-min-heapsize=131072 | 19.0 GB | 460 s |
| both params pinned | 3.8 GB | 454 s |
| plain -O2, once under a 22 GB job | 3.8 GB | 311 s |

The last row suggests the run depends on something in the environment,
not only on the command line. The checks so far:
- crtl's sysconf(_SC_PHYS_PAGES/PAGESIZE) and getrlimit give what glibc
  gives.
- physmem_total() is 92 GiB.
- The params read at ggc_collect are right.

Next: break in ggc_collect over a whole run and count the collections with
and without the params (G.allocated, allocated_last_gc). A glibc-built 4.8.5
as a reference would settle whether this is 4.8.5 itself.

## 2026-12-24 later: not the params either

The same compile with the DEFAULT params, started from a Python parent that
samples pxx's heap counters (one heap in g48r: its objects are gcc-built),
finished in 5 min at about 2 GB RSS, with malloc live under 1 GB. The
19 GB runs were all started under /usr/bin/time from a shell. So the
difference follows how the process is started (environment, stdio, ASLR?),
not the GC values. Not chased further; the recipe pins the params anyway.

## 2026-12-24 (pxx2): not the movd bug

pxx's assembler encoded `movd %r64, %xmm` as the 32-bit move until
deb45b1a60. The pxx-built 4.8.5 cc1plus has only one 32-bit gp<->xmm movd
(objdump), so that bug does not explain this ticket.

## 2026-12-24 (pxx2): the defaults ARE the pinned values

`g++ -v` of the pxx-built 4.8.5 (g48r) on seven shows the driver passing
`--param ggc-min-expand=100 --param ggc-min-heapsize=131072` to cc1plus on
its own (physmem 24214329 pages, no rlimits). Pinning them in CXXFLAGS
passes the same values again, so it cannot change the GC. The 19 GB against
3.8 GB must come from something else that differed between those two runs:
the file, -g, the jobs running beside it, or the build of g48r itself.
Next: measure one insn-recog.cc compile twice, with and without the
params, nothing else changed. If it is the same both times, close this
ticket and drop the params from gcc14/build.sh.

## 2026-12-24 (pxx2): measured, not a bug; closed

One insn-recog.cc compile by g48r at -O2 -g on seven, nothing else running
(job 20261224-142815-f11c): without the params 18952804 kB max RSS, with
them 18953548 kB. The same. The 3.8 GB figure was from a compile that
differed in something else, not the params. That file simply needs 19 GB
under 4.8.5. gcc14/build.sh no longer passes the params, and its comment
says so.
