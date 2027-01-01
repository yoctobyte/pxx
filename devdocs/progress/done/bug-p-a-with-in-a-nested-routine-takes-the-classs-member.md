---
summary: "Pascal: in a nested routine, `with R do Fld := 1` changed the class's own Fld"
type: bug
prio: 50
track: P
status: done
---
# A `with` in a nested routine takes the class's member

The lifter writes `__nestself.` before a bare member name without knowing the `with` operands. DropNestSelfInWith takes the prefix off again where the operand has a member of the name. Silent, also in v458. Test: `test_a_nested_routine_and_the_classs_members`.
