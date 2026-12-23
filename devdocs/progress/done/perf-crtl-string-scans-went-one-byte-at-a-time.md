---
prio: 45
---
# perf: crtl strlen, strcmp and memchr went one byte at a time

- **Type:** performance. **Opened and fixed:** 2026-12-23.

On x86-64 and aarch64 they now go by aligned eight-byte words
(lib/crtl/src/string.c, PXX_WORD_SCAN). An aligned word stays in one page, so
the read past the terminator cannot fault. strcmp does so only when both
strings have the same offset modulo 8. The 32-bit targets keep the byte loops,
for code size.

100000 calls on 4 KB at -O2, seconds, before and after: strlen 1.32 / 0.17,
strcmp 1.66 / 0.23, memchr 1.20 / 0.26.

Row c_crtl_string_scans: every length to 39 against an unreadable page. It is a
correctness row; the older library passes it too.

Still by bytes: strchr, strnlen, strncmp, strcpy, memrchr; and memcpy, memset
and memcmp on aarch64.
