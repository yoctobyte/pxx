---
summary: "Pascal: inside `with r do`, `unit.X` read and wrote r.X"
type: bug
prio: 50
track: P
status: done
---
# `with` takes a unit-qualified name

ParseLValueAST asked the `with` operands before it looked at the qualifier; a name after a dot is no longer offered to them. Silent, also in v458. Test: `test_a_with_and_a_unit_qualified_name`.
