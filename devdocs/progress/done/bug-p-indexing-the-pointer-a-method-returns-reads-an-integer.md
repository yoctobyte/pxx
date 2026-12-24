---
summary: "`c.M[2]`, M a method that returns a typed pointer, was read as an Integer"
type: bug
prio: 65
track: P
---

# `c.M[2]`, M a method that returns a typed pointer, was read as an Integer

**Status: fixed 2026-12-24 (dupwt).** Silent. The same for an element of a field that is an array of pointers, `r.G[1][2]`.

Tests: test_index_the_pointer_a_method_returns, test_index_an_element_of_an_array_of_pointers.
