---
summary: "s += x on a string crashed at run time, in every spelling"
type: bug
prio: 80
track: P
---

# Compound assignment to a string crashed

**Status: fixed 2026-12-25 (dupwt).** `s += 'x'` compiled to C's compound assignment, which treats the variable as a
number behind an address; for a string the address was the text itself. Sets,
variants and records with operators went wrong the same way. For everything
that is not a number or a pointer the statement is now `a := a + e`, built with
the ordinary operators. Targets with a cast or in parentheses take += too.

An index with a call in it (`a[Next] += 'x'`) runs once; fpc 3.2.2 runs it
twice. A property is accepted as a target where fpc refuses it.
