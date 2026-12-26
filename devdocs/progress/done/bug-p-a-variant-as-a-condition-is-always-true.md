---
summary: "if v then, while v do and until v tested the address of the Variant, so False, 0 and an empty one all counted as True, silently"
type: bug
prio: 90
track: P
---

# if v then, while v do and until v tested the address of the Variant, so False, 0 and an empty one all counted as True, silently

**Status: fixed 2026-12-25 (dupwt).** IRLowerCondJump converts a Variant leaf with VariantToBool. Left as it is: Boolean and Variant holding a text (b and v with v = the text True) raises; fpc converts the text.
