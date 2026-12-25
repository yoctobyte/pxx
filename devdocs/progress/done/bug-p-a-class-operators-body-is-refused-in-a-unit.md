---
summary: "class operator TRec.+ in a unit: expected method name"
type: bug
prio: 55
track: P
---

# A class operator's body was refused in a unit

**Status: fixed 2026-12-25 (dupwt).** Programs parsed `class operator TRec.+ (...)`, the implementation section of a
unit did not. lib/rtl guards such bodies with PXX_UNIT_CLASS_OPERATOR until a
pin has this.
