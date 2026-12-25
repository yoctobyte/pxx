---
summary: "s.Split(".") crashed: one Char for an array of Char passed the character as the array"
type: bug
prio: 85
track: P
---

# s.Split(".") crashed: one Char for an array of Char passed the character as the array

**Status: fixed 2026-12-25 (dupwt).** Other types were refused. One value of the element type is an array of one,
as in fpc, by const, value and var; a string literal for array of Char is its
characters. An overload that takes the value itself wins.
