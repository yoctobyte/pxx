---
summary: "LongInt(w) with w: array[0..1] of Word, Int64(b), Double(b) gave the address of the array instead of its bytes, silently"
type: bug
prio: 85
track: P
---

# LongInt(w) with w: array[0..1] of Word, Int64(b), Double(b) gave the address of the array instead of its bytes, silently

**Status: fixed 2026-12-25 (dupwt).** ArrayBitsNode reads the bytes at the width of the cast; an array of another size is refused, as fpc does. Records were right already.
