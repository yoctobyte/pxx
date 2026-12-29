---
summary: "Length(p) and `w := p` of a PWideChar gave twice the length"
type: bug
prio: 70
track: P
---

# Length(p) and `w := p` of a PWideChar gave twice the length

**Status: done 2026-12-29 (dupwt).** Silent since 7ae88f3649: the conversion always built a UTF-16 block, which a program without PXX_WIDE_PAYLOAD reads as bytes. Such a program gets PXXNarrowFromPWChar now, one byte per unit as before. Found by Track T (test_length_of_a_pwidechar_counts_utf16_units).
