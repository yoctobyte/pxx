---
slug: bug-o-appending-to-a-string-that-is-not-a-plain-variable-copies-all-of-it
track: O
prio: 85
type: bug
status: done
created: 2026-12-24
owner: claude-dupwt
summary: "X := X + y was quadratic for a field, var parameter, element or pointer, and read a freed string when y assigned X"
---

# Appending to a string that is not a plain variable copies all of it

`s := s + x` appends in place when s is a plain variable and x a variable or a
literal. For every other shape a new string of everything was built: a field, a
var parameter, an array element, `p^`, a second operand (`s + a + b`), a
function call in the added part. 40000 appends of 18 characters:

| | before | after |
|---|---|---|
| var parameter | 35 s | 7 ms |
| `s := s + ', ' + h` | 4.6 s | 9 ms |
| record field (20000) | 9.8 s | 2 ms |
| object field (20000) | 3.4 s | 3 ms |

The C++ front end builds its output through a var parameter: a unit with a
145-element std::tuple went from 51 to 7 seconds.

It was also wrong. The old string was read first and not retained, so in
`x := x + f` with an f that assigns x, the sum read a freed string.

IRStrAppendRewrite (ir.inc) turns the assignment into a call of PXXStrAddStr or
PXXStrAddChar. The added part is computed first, as fpc does with one operand;
in a longer sum with a call, a variable or a record field gives its old value,
also as fpc does (PXXStrAddHeld).

Tests: test_string_append_to_any_destination, test_string_append_order.
