---
prio: 10
track: A
status: open
summary: "A 64-bit integer converted to Single / float goes through Double and is rounded twice, so a value just above a tie comes out one unit low."
---

`(float) 0x4000004000000001LL` is 0x1.000002p+62 with gcc and 0x1p+62 with pxx;
the same for unsigned long long, negatives, implicit conversions, constants, and
Pascal (`s := l` gives $5E800000, fpc $5E800001).

Fix idea that works on every target: when the magnitude is 2^53 or more, fold the
low 11 bits into a sticky bit 11 before the conversion to double, which is then
exact, and the narrowing rounds once. On x86-64, `cvtsi2ss` does it directly
(signed). `_mm_cvtsi64_ss` in crtl has the same defect.

Prio 10: it is one unit in the last place, for values of 2^53 and up just above a
tie, and the owner's rule is that speed beats last-ULP parity (2026-09-23). Only
worth doing where it costs nothing, e.g. `cvtsi2ss` straight into the register on
x86-64, which is also shorter than going through double.
