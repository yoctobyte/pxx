---
summary: "`T.Create.Go;` and `T.Num(3).Go;` as statements were refused"
type: bug
prio: 35
track: P
---

# `T.Create.Go;` and `T.Num(3).Go;` as statements were refused

**Status: fixed 2026-12-24 (dupwt).** The class without a constructor of its own answered "class method not found", the
other form "a statement cannot start with .".

Tests: test_statement_starts_with_implicit_create,
test_statement_starts_with_a_constructor.
