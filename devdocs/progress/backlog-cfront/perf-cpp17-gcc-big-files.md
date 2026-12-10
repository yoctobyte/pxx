---
title: "C++17: compile time and memory on gcc's big files"
status: in-progress
owner: claude-pxx2
area: cxx17-frontend
created: 2026-12-10
---

# Compile time and memory on gcc 15's big files

State on 2026-12-10 (a pause that day was lifted the same day).

## Done (master, 2026-12-10)

- 6ac35cf3e6, 35a26ce6c6, cdbc2c2535: the C emitter's strings grow in place;
  types intern by fields; CtIntS one string. The 7-9.5 GB files are now
  under 0.5 GB; insn-automata 9.3 GB -> 1.6 GB.
- da723fcf6d: consecutive `case` labels parse flat (insn-dfatab and
  insn-latencytab segfaulted on a run of 1642); `else if` chains are emitted
  flat.
- f037c2b805: regcall loop check linear; no discarded escape scans; braced
  locals no longer copy the function body. gimple-match-9: 249 s / 3.4 GB ->
  ~33 s / 0.5 GB.
- 6b466e989a: the ELF symbol memo keeps 8 libraries. c-parser 56 -> 21 s.
- CxbVirtSlot memo (with this file): range-op front end 30 -> 20 s.

Every change was checked as giving byte-identical output (emitted C, and
objects where measured).

## Next, when resumed

- Re-rank on a fresh census (census-b timing.raw from the current master).
  The front end's remaining time is spread across the parser (CpIs,
  CpSkipMarks, token copies) and the C preprocessor's per-character
  AppendChar.
- range-op.cc is still 20 s in the front end; profile again (vtable keys:
  CxaVKey/CxaMType mangling is probably still recomputed per class).

## How to measure

There is no perf (perf_event_paranoid=4). The attach sampler, the map
symbolizer and the census-row rerun scripts were in the session scratchpad.
Rebuild them as needed: gdb attach (the child calls prctl PR_SET_PTRACER),
`$pc` plus a stack scan for return addresses in the code range, symbolized
with a `--map` build of compiler.pas. For the C stage, place that build in
compiler/ so it finds its builtin units. Run every compile under
`systemd-run --user --scope -p MemoryMax=8G -p MemorySwapMax=0` plus a
timeout.
