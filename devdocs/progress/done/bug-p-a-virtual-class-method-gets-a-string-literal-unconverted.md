---
summary: "A string literal passed to a virtual class method printed memory"
type: bug
prio: 85
track: P
---

# A virtual class method got a string literal unconverted

**Status: fixed 2026-12-25 (dupwt).** `TB.M('abc')` with `class procedure M(const s: string); virtual;` passed the
address of the literal's blob: wrong length, garbage text. Older than this
month for longer literals; one-character ones worked until 82c0988e70 turned
them into strings first (test_inherited_in_a_class_method showed it on seven).
The conversions of an instance's virtual call are one function now,
IRVirtualArgNode, and the class method's call uses it.
