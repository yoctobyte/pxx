---
summary: "`var c: class of TFoo` was refused, and `class of TObject` accepted no class but itself"
type: bug
prio: 35
track: P
---

# `var c: class of TFoo` was refused, and `class of TObject` accepted no class but itself

**Status: fixed 2026-12-24 (dupwt).** A class reference had to be named in a type section first. It is accepted
wherever a type is written now: variables, fields, array elements, also for a class
that is declared later. Assigning a class to a `class of TObject` was refused as
no descendant.

Tests: test_class_of_without_a_named_type,
test_class_of_a_forward_class_in_a_field.
