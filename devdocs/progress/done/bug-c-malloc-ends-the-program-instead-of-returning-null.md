---
slug: bug-c-malloc-ends-the-program-instead-of-returning-null
track: C
prio: 20
type: bug
status: done
owner: pxx2
created: 2026-12-08
found-by: pxx2, lib/cxxrt (operator new's std::bad_alloc)
tags: [crtl, heap, malloc]
summary: "C's malloc/calloc/realloc ended the program when the heap could not grow ('pxx: out of memory (heap arena mmap failed)', exit 203) where C promises NULL, and malloc(SIZE_MAX) returned an 8-byte block: the size arrived negative and PXXAlloc rounds a size <= 0 up to 8. Fixed: a PXX_ALLOC_MAYFAIL flag bit, passed by C's bridge only."
---

# C's malloc ends the program instead of returning NULL

## Measured 2026-12-08

    p = malloc(SIZE_MAX / 4);   pxx: "pxx: out of memory (heap arena mmap failed)", exit 203
    p = malloc(SIZE_MAX);       pxx: an 8-byte block       gcc: NULL, ENOMEM

A C++ `operator new` turns malloc's NULL into std::bad_alloc, which the
program can catch; with pxx's malloc the process ended first.

## Fix

- builtinheap.pas: `PXX_ALLOC_MAYFAIL` (interface), a flag bit in the align
  argument like PXX_ALLOC_NOZERO. With it, a refused arena or big-block
  mapping returns nil, restoring HeapPtr/HeapEnd and the live-byte count
  and releasing the heap lock. PXXRealloc returns nil and leaves the old
  block when the grow fails. The -dPXX_LIBC_HEAP profile honours it too.
  Without the bit nothing changes: Pascal's GetMem still ends with 203 and
  the message (test_heap_oom_reports passes as before).
- pxxcio.pas: `__pxx_malloc`/`__pxx_realloc` pass the bit and refuse a
  negative size (above PTRDIFF_MAX).
- crtl stdlib.c: malloc, realloc and calloc set errno to ENOMEM.

Row c_mallocnull26 (test/c_malloc_null.c) against gcc, x86-64: the test's
sizes assume 64 bits (on i386 a 1 GiB request can succeed).
