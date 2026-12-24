---
summary: "F('4142', b, 2) with b: array of Char and PChar parameters was refused as a Char value"
type: bug
prio: 45
track: P
---

# F('4142', b, 2) with b: array of Char and PChar parameters was refused as a Char value

**Status: fixed 2026-12-24 (dupwt).** The literal's coercion pass judged the array by its element kind. test_char_array_argument_beside_a_literal.
