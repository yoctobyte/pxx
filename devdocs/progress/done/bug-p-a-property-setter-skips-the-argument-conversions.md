---
summary: "The value of a setter method was not converted like an argument"
type: bug
prio: 60
track: P
---

# A setter method's value was not converted like an argument

**Status: fixed 2026-12-25 (dupwt).** `o.Arr := [4, 5]` passed an empty array,
`o.S := pchar` one character, and an implicit operator was ignored. One parser
for the value (ParseSetterValue) at the eight places that build a setter call.
Also: an operator from a record to a number or string applies to arguments, on
every kind of call; `K := 9` in a method, for `property K index 3`, lost the
index argument (crash); `o.M(MkArr)` with a function that returns a fixed array.
