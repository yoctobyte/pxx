---
slug: bug-a-every-pxx-object-calls-its-own-heap
title: "Every pxx object called its own copy of the heap, so memory freed in another object was never reused"
track: A
prio: 80
type: bug
status: done
created: 2026-12-24
found-by: pxx2 (cc1plus 4.7.4 built by pxx: 6.6 GB on insn-recog.c, glibc build 0.5 GB)
owner: pxx2
summary: "crtl and the builtin Pascal units are WEAK in every --emit-obj object, so the linker keeps one copy, but an object's OWN calls to them were baked to its own copy (only --function-sections relocated them). Each object that mallocs therefore had a private heap: libiberty's xmalloc.o allocated from its heap, every other object's free() put the block into the first object's bins, and xmalloc's heap never got a byte back. Calls to a weak runtime copy are now relocations always (ObjProcIsSharedWeak)."
---

Measured on seven, same preprocessed insn-recog.c (gcc 4.8.5's):

| cc1plus 4.7.4 | -O0 | -O1 | -O2 |
|---|---|---|---|
| glibc-built | 0.42 GB | 0.46 GB | 0.50 GB |
| pxx-built | 1.2 GB | 3.7 GB | 6.6 GB |

How it was found:
- The reference cc1plus's malloc stream (tools/heaptrace/mtrace.c),
  replayed against pxx's heap (replay.c), peaks at 535 MB against glibc's
  486 MB. So the allocator itself is fine on the same calls.
- gcc's GC is not the cause: 112 MB with ggc-min-expand=0.
- strace shows fifteen 256 MiB arena maps at -O1, so the excess is malloc'd.
- The heap counters of the copy behind `malloc` read 0. xmalloc calls an
  unnamed local malloc, which calls xmalloc.o's own PXXAlloc with its own
  globals (0xd3d0770 against 0xb41ced0).

Repro: test/c_obj_one_heap_a.c + _b.c, malloc in one object and free in
the other, gives `reuse 0` before and `reuse 1` after. 200000 x 4 KiB:
802 MB before, 392 KB after.

The ObjProcBind note ("weak keeps ONE copy... every caller reaches the same
allocator") held only for calls between objects. Not on a private-runtime
(ESP) object and not in a shared library, which keeps its calls inside
itself.

The pxx-built gcc ladder (gcc 4.7.4 building 4.8.5 and 14.3) has to be
rebuilt with this before the gcc 14 OOM on insn-recog.cc can be retried.
