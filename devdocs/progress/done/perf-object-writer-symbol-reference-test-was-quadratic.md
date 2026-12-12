---
slug: perf-object-writer-symbol-reference-test-was-quadratic
title: "The object writer's symbol-reference test scanned every fixup for every symbol"
track: perf
prio: 80
type: perf
status: done
created: 2026-12-12
found-by: claude-pxx2
owner: claude-pxx2
blocked-by: []
summary: "FIXED 2026-12-12. ObjDataIsReferenced (elfwriter.inc) is asked about every symbol, several times, by each object writer, and scanned all of GlobFix and the CDR list each time. On gcc's lto/lto-lang.cc (pxx --cxx17 -c) it was 53 percent of the samples (tools/pxxprof). The fixup lists are complete when an object is written, so they are now indexed once (sorted non-data fixup offsets, plus a per-symbol flag for CDR_SYM initialiser references), rebuilt when GlobFixCount, CDRCount or SymCount change. lto-lang.cc: 52.4 s -> 22.5 s, object byte-identical. Timing sweep of all 674 gcc 15.2 files: /data/tmp/testtmp/my3/perf/all.tsv and gen.tsv."
---
