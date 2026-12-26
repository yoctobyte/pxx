---
summary: "p^[1] with p: ^TD, TD = array of array[0..1] of Integer read the second NUMBER, not the second row: wrong values, silently"
type: bug
prio: 80
track: P
---

# p^[1] with p: ^TD, TD = array of array[0..1] of Integer read the second NUMBER, not the second row: wrong values, silently

**Status: fixed 2026-12-25 (dupwt).** A pointer to such an array recorded the bare number as its element, where fields and elements record the hidden record of the row. ArrTypePointeeTk/Rec now answer for all five places that load a pointee.
