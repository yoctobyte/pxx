---
summary: "In a `with`, a constant or an intrinsic hid the field or the helper method of its name"
type: bug
prio: 55
track: P
---

# In a `with`, a constant or an intrinsic hid the field or the helper method of its name

**Status: done 2026-12-28 (dupwt).** `const B = 6;` and `with r do WriteLn(b[1])`: refused, or 6 for a plain field. `with a do WriteLn(Abs(2))` with a helper that has Abs called the intrinsic. A name the operand has goes to the lvalue parser at once.
