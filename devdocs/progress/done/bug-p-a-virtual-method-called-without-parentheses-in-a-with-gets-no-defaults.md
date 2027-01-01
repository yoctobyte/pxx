---
summary: "with o do m; (o as T).m; c.ClassMethod; with every parameter defaulted passed no arguments: garbage or a crash"
type: bug
prio: 90
track: P
status: done
---
# A virtual method called without parentheses gets no defaults

A direct call has its defaults filled while lowering, a virtual one only by the parser. Two
of the paths that parse a method name did not when no `(` follows: the chained selectors
(`with`, casts) and the class methods.

In v458 and before. Fixed 2027-01-01. Tests: `test/test_virtual_calls_without_parentheses_get_their_defaults.pas`, `test/test_virtual_class_methods_without_parentheses.pas`, `test/test_defaults_of_many_types_through_virtual_calls.pas` (compared with fpc).
