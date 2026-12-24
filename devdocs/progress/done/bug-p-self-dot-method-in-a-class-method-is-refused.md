---
summary: "`Self.Create`, `Create` and `Self.Other(x)` in a class method are refused"
type: bug
prio: 45
track: P
---

# `Self.Create`, `Create` and `Self.Other(x)` in a class method are refused

**Status: fixed 2026-12-24 (dupwt).** In a class method Self is the class. `Self.X` and a bare constructor name were
refused; both now work and construct the class the method was called on.

Tests: test_class_method_self_constructor, test_class_method_bare_constructor.
