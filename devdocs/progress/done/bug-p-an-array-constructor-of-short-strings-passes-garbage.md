---
summary: "['a', 'bcd'] for an array of string[N] parameter arrived as garbage; assigning such a list was refused"
type: bug
prio: 60
track: P
---

# ['a', 'bcd'] for an array of string[N] parameter arrived as garbage; assigning such a list was refused

**Status: fixed 2026-12-24 (dupwt).** The list is built in a hidden dynamic array, which was made without the N of
`string[N]`, so its elements had another size than the callee reads. The
capacity now travels on the constructor node (ASTSLen, unused without fixed
rows), from the parameter, variable, field or named type.

`a := ['x']` on a dynamic array of string[N] was refused ('SetLength: dynamic
array of record/string not yet supported').

Tests: test_array_of_short_string_literals,
test_short_string_array_assign_concat_insert.
