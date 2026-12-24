---
summary: "In a method, a builtin wrote the global instead of the field of the same name"
type: bug
prio: 60
track: P
---

# In a method, a builtin wrote the global instead of the field of the same name

**Status: fixed 2026-12-24 (dupwt).** Silent. With a global `n` and a field `n`, `Inc(n)`, `Str`, `Val`, `Include`,
`New` and SetLength inside a method changed the global; `n := 5` was right. They
use the same rule now (OwnFieldBeatsSym). A `for` loop did the same; fpc refuses a
field as counter and so does pxx.

The other direction: a field named `eof` or `paramcount` was hidden by the builtin
when read (reported by pxx-nilpy).

Tests: test_builtin_writes_the_field_not_the_global,
test_field_hides_a_global_of_the_same_name,
test_field_hides_a_builtin_of_the_same_name.
