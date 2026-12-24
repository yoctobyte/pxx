---
summary: "`inherited` in a class method is refused"
type: bug
prio: 45
track: P
---

# `inherited` in a class method is refused

**Status: fixed 2026-12-24 (dupwt).** It answered "inherited call outside method". And an instance method calling an
inherited CLASS method handed it the instance as its class.

Test: test_inherited_in_a_class_method.
