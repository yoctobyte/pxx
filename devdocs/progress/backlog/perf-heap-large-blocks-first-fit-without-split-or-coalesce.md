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
