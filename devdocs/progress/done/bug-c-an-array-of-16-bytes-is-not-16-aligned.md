---
track: C
type: bug
prio: 50
status: done
found: 2026-12-23
found-by: the regression runs on seven (run 17)
summary: "x86-64: an array variable of 16 bytes or more had its element's alignment; the psABI says 16, and SSE memory operands need it."
---

# An array of 16 bytes is not 16-aligned

psABI 3.1.2: an array variable of at least 16 bytes is aligned to 16. pxx used
the element's alignment for .bss and for locals, so `pshufb mask, %xmm0` with a
plain `static unsigned char mask[16]` crashed or not, depending on what the
library had put before it (c_inline_asm_longlong_ssse3_sha_indirect_call).
Globals, statics and locals of C programs on x86-64 follow the rule now.

Test: c_arrays_of_16_bytes_are_16_aligned.
