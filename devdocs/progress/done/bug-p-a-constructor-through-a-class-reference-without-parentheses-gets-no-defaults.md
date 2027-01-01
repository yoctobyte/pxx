---
summary: "c.Create, c a class reference and every parameter defaulted, passed no arguments: garbage or a crash"
type: bug
prio: 90
track: P
status: done
---
# A constructor through a class reference without parentheses gets no defaults

`c.Create()` was right. The defaults are those of the declared class, as in fpc.

In v458 and before. Fixed 2027-01-01. Tests: `test/test_a_constructor_through_a_class_reference_gets_its_defaults.pas` (compared with fpc).
