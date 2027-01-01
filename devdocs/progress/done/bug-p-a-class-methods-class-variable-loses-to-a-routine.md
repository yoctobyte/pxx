---
summary: "Pascal: in a class method, a class variable or class method lost its name to a global routine"
type: bug
prio: 50
track: P
status: done
---
# A class method's class variable loses to a routine

The rule that a member hides a free routine asked only for instance methods. ClassBodyTakesName is the same rule without an instance. Test: `test_a_class_variable_and_a_units_routine`.
