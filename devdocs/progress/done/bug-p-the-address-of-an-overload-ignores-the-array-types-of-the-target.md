---
summary: "p := @F took the first F declared, whatever the type of p: a crash with F(string) and F(Integer)"
type: bug
prio: 85
track: P
---

# p := @F took the first F declared, whatever the type of p: a crash with F(string) and F(Integer)

**Status: fixed 2026-12-27 (dupwt).** PickAddressedOverload chooses by the type of the target: assignments, fields,
constants, arguments and methods.
