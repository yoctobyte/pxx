---
track: N
prio: 35
type: bug
blocked-by: []
summary: "`f = functools.partial(int, base=2); f('101')` segfaults."
---

# functools.partial over a builtin type

Found 2026-12-23. A type in value position is a VT_BTYPE value, which partial
stores and then calls as a code address.
