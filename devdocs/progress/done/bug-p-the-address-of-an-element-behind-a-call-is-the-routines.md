---
summary: "q := @x.GetL(2)^[0] gave a wrong address, silently; @x.L[2]^[1] through a getter and @(a^[1]) were refused"
type: bug
prio: 85
track: P
---

# q := @x.GetL(2)^[0] gave a wrong address, silently; @x.L[2]^[1] through a getter and @(a^[1]) were refused

**Status: fixed 2026-12-25 (dupwt).** The operand of @ took x.GetL for a method reference. A call or a property with ^ or [ behind it is parsed as a value.
