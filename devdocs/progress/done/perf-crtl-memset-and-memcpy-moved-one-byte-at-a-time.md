---
prio: 60
---
# perf: crtl's memset, memcpy, memmove and memcmp went one byte at a time

- **Type:** performance. **Opened and fixed:** 2026-12-23.

Found by profiling pixman's tests, where pxx's code was 12 to 26 times slower
than gcc's: 60% of all instructions were memset, about fifteen a byte.

lib/crtl/src/string.c has x86-64 versions now: `rep movsq` / `rep stosq` (not
the byte forms, slow on a CPU without ERMS) with the last eight bytes apart,
two overlapping moves for 16 bytes and less, and eight bytes a step for
memcmp and a memmove upwards. Other targets keep the small byte loops.

pixman tests, pxx -O2, seconds before / after / gcc -O3, same checksums:

| test | before | after | gcc |
|---|---|---|---|
| blitters-test 1 60000 | 5.44 | 2.10 | 0.30 |
| scaling-test 1 60000 | 3.98 | 1.66 | 0.27 |
| glyph-test 1 3000 | 19.87 | 7.63 | 0.71 |
| solid-test 1 60000 | 33.81 | 28.75 | 1.79 |

Row c_crtl_memory_functions: every length to 80, every alignment, every
overlap to 40, nothing written outside the block. A correctness row only: the
byte loops were right, just slow.

Open: aarch64 and i386 still go by the byte, and strlen and memchr everywhere.
