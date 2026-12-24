# perf: the heap's large blocks are first fit, never split, never coalesced

PXXAlloc (compiler/builtin/builtinheap.pas) keeps sizes up to 512 bytes in
exact-size bins. Everything larger goes on ONE singly linked free list:

- first fit hands out the WHOLE block, so a 600-byte request can take a
  2 MB array that a doubling just freed, and the rest is lost until that
  block is freed again;
- freed neighbours are never merged, so a series of growing requests
  (realloc doubling, `s := s + x`) never reuses what it freed;
- the walk is linear in the list's length.

The same heap backs crtl's malloc (lib/crtl/src/stdlib.c through
__pxx_malloc), so every C and C++ program pxx builds inherits it.

Seen 2026-12-23:
- pxx's gas front end built .strtab by appending, so 20k labels took 1 GB
  (fixed at the call site in fb20e37c83, the allocator is unchanged);
- cc1plus from the pxx-built g++ 4.7.4 peaked at 10.9 GB and took 291 s
  on gcc 4.8.5's insn-recog.c. Not yet proven to be this, but obstacks,
  vec growth and GC pages are exactly the pattern above.

A quick split-the-rest experiment (rest >= 72 bytes back onto bin or
list) made the gas case WORSE (20k labels: 2.8 GB, 92 s): without
coalescing, splitting only cuts big free blocks into pieces nothing asks
for. So the fix is a real allocator for the large path. Two candidates:
size classes for large blocks plus boundary tags for coalescing, or
mmap/munmap for blocks above a threshold (say 128 KB) so they go back to
the kernel.

How to measure: build with -dPXX_ALLOC_CENSUS -dPXX_ALLOC_BIG (lists every
allocation of 64 KB or more) and compare with tools/census_at_exit.sh.
Every program shares this allocator: compare the compiler's fixedpoint
time, and the nilpy and ESP leak rows, before landing.

## 2026-12-23: cause confirmed, first step landed

On seven, cc1plus (pxx-built 4.7.4) on gcc 4.8.5's insn-recog.c: with
-fmem-report, gcc's GC memory totals 164 MB allocated, 122 MB used, while
the RSS peaks at 10.85 GB. --param ggc-min-heapsize=4096
--param ggc-min-expand=30 changes nothing (10.7 GB). Host g++ 15 needs
282 MB on the same file. So the memory is lost in malloc/realloc/free.

First step (this commit):
- the large free blocks sit in power-of-two size classes (LargeBins); a
  request searches its own class and the one above, so it takes a block
  at most 4x its size and otherwise bumps fresh memory;
- PXXRealloc grows the block that ends at the bump pointer in place.
The compiler compiling itself: 1.49 GB / 81 s -> 1.33 GB / 75 s.

Still open: freed neighbours are never merged, and nothing goes back to
the kernel. Measure cc1plus again with this allocator before going
further.

## 2026-12-23: big blocks go back to the kernel

On x86-64 hosted (not under PXX_HEAP_DEBUG), a request of 1 MiB or more
gets its own mapping and PXXFree unmaps it (HEAP_DIRECT). The compiler
compiling itself: 1.32 GB -> 424 MB peak, same time (83.9 s / 82.8 s at
one load), output byte-identical. An 8-thread malloc/realloc/free stress
(--threadsafe) and the C11 threads row pass. Still open: merging freed
neighbours below 1 MiB, and the other architectures.

## 2026-12-24 (pxx2): the cc1plus case was not the allocator

The 10.9 GB (later 6.6 GB) cc1plus was one heap PER OBJECT: calls inside
an object to the weak runtime copies were baked, so libiberty's xmalloc
never got its frees back. Fixed in 70bf505515
(bug-a-every-pxx-object-calls-its-own-heap). The reference cc1plus's malloc
stream replayed against this heap (tools/heaptrace) peaks at 535 MB
against glibc's 486 MB. What is still open here (merging freed neighbours
below 1 MiB, other architectures) is a 10%-class gain, not a blocker.

## 2026-12-24 (dupwt): sizes above 512 bytes are rounded, a growing block reuses its predecessors

Requests of 0.5 KB to 1 MB kept their exact size, so a block that grows step by
step never fitted one freed before it. PXXAlloc rounds them up to one of eight
sizes per power of two (HeapRoundLarge; not on ESP, where RAM is counted).

| | before | after | fpc / gcc |
|---|---|---|---|
| `t := s + x; s := t`, 20000 steps to 380 KB | 3.7 GB, 10.7 s | 8.7 MB, 3.2 s | 1.5 MB, 2.7 s |
| C realloc growth plus random malloc/free of 0.5-20 KB | 1.66 GB, 4.4 s | 34 MB, 0.5 s | 24 MB, 0.1 s |
| the compiler compiling itself | 522 MB | 530 MB | |

Test: test_heap_reuses_blocks_that_grow. What is left, merging freed
neighbours below 1 MB, has no program that needs it.
