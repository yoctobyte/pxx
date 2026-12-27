---
summary: "A real stored in a Currency kept all its digits"
type: bug
prio: 30
track: P
---

# A real stored in a Currency kept all its digits

**Status: fixed 2026-12-27 (dupwt).** Currency is still a Double, with an identity (SEM_CURRENCY) beside the kind. PasCurRound rounds where a real is assigned, passed or cast, a literal beside a Currency becomes one, and an expression keeps its digits until it is stored or written. Constant arrays are rounded before they are baked. A routine with a Currency is not inlined: the slots of the inliner carry no identity. fpexprpars tests: 590 of 591; the last is exp(81*ln(2)) in 64 bits.

Left: overloads for Currency and Double are one routine; Val into a Currency and elements of an open array constructor are not rounded; literals halfway between two values round by their Double.
