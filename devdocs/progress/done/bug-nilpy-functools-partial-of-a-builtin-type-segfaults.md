---
track: N
prio: 35
type: bug
blocked-by: []
summary: "`f = functools.partial(int, base=2); f('101')` segfaults."
status: done
---

# functools.partial over a builtin type

Found 2026-12-23. A type in value position is a VT_BTYPE value, which partial
stores and then calls as a code address.

## Fixed

`PyBTypeCallArgs` (pyeval): a builtin type in a value takes `int(s, 2)`,
`int(s, base=2)`, `dict(m, a=1)`; anything else raises TypeError. Test:
test_nilpy_a_builtin_type_value_takes_base_and_keywords. Not covered:
`partial(print, sep='-')`, a keyword to a builtin function in a value.

## Log
- 2026-12-23 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
