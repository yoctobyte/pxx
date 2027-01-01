---
summary: "C: `int c, (*b) = &c;` in a function was \"expected ';'\""
type: bug
prio: 20
track: C
status: done
---
# A later pointer declarator in parentheses is refused

CSplitRowSiblings drops the redundant pair. Test: `c_a_later_declarator_in_parentheses`.
