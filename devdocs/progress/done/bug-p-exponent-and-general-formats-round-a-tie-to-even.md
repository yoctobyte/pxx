---
summary: "1234.5 with four digits gave 1234 / 1.234E+03"
type: bug
prio: 15
track: P
---

# 1234.5 with four digits gave 1234 / 1.234E+03

**Status: fixed 2026-12-28 (dupwt).** ffExponent, ffGeneral, %e and %g round an exact tie away from zero, as ffFixed did.
