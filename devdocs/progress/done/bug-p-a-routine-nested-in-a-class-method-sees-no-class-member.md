---
summary: "Pascal: a routine nested in a class method took the global constant, and could not call class methods or use Self"
type: bug
prio: 50
track: P
status: done
---
# A routine nested in a class method sees no class member

The lifted body is now parsed with the class of the method (LiftMethCls), and Self is captured like a parameter. Silent for constants, also in v458. Tests: `test_a_routine_nested_in_a_class_method`, `test_a_routine_declared_below_and_a_units_routine`.
