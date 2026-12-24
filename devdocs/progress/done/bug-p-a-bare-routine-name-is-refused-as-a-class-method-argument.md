---
summary: "mode Delphi: a routine or method name as an argument of a method, constructor or class function"
type: bug
prio: 45
track: P
---

# mode Delphi: a routine or method name as an argument of a method, constructor or class function

**Status: fixed 2026-12-24 (dupwt).** Accepted for plain routines only. Also: with an overload for a method pointer and
one for a routine pointer, the right one is chosen.

Tests: test_bare_routine_name_as_a_method_argument, test_overload_method_pointer_or_routine.
