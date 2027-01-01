---
summary: "Pascal: in a routine nested in a method, a global hid the class member of the same name"
type: bug
prio: 50
track: P
status: done
---
# A global hides a class member in a nested routine

The scan that lifts nested routines looked for a member only when no symbol had the name; now only a local or parameter of the enclosing routine comes first. Silent, also in v458. Tests: `test_names_in_methods_nested_routines_and_with`, `test_a_nested_routine_and_the_classs_members`.
