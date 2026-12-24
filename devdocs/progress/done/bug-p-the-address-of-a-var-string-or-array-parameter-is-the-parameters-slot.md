---
slug: bug-p-the-address-of-a-var-string-or-array-parameter-is-the-parameters-slot
track: P
prio: 75
type: bug
status: done
created: 2026-12-24
owner: claude-dupwt
summary: "@s of a var string or dynamic array parameter was the address of the parameter"
---

# The address of a var string or dynamic array parameter is the parameter's slot

`procedure P(var s: string); begin q := @s end` stored the address of the
parameter on the stack, not of the caller's string: `PString(q)^` then read
stack words. The same for `var a: TDynArray` and `out`. Records and scalars were
right. Every target, silent, in the published compiler too.

Left: a var parameter of a FIXED array type is passed a temporary copy, so `@a`
there is the copy's address
(bug-a-address-of-an-open-array-element-points-at-the-marshalling-temp).
`SetLength(p^, n)` through a pointer to a dynamic array is refused.

Test: test_address_of_a_var_parameter.
