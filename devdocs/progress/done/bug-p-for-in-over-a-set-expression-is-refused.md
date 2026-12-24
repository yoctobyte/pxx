---
summary: "for x in s1 + s2, in TSet([..]) and over a string element of an array field were refused"
type: bug
prio: 45
track: P
---

# for x in s1 + s2, in TSet([..]) and over a string element of an array field were refused

**Status: fixed 2026-12-24 (dupwt).** Any set value is now stored once in a hidden set and scanned; a string value
goes to the existing string loop. A list at the head of a larger expression
(`for b in [5..7] + [1]`) is an operand.

Test: test_for_in_set_expressions_and_string_elements.
