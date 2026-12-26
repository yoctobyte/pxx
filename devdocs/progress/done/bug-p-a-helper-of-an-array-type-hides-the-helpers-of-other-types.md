---
summary: "With a helper for an array type in scope, i.Bump on an Integer was refused; F(x).Join and r.Points.Xs were refused too; a variable hid a with field of the same name before a helper method"
type: bug
prio: 55
track: P
---

# With a helper for an array type in scope, i.Bump on an Integer was refused; F(x).Join and r.Points.Xs were refused too; a variable hid a with field of the same name before a helper method

**Status: fixed 2026-12-25 (dupwt).** FindHelperForSem skips array helpers; HelperForArrNode and ArrHelperOnCall find them by type.
