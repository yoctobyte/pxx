---
summary: "{$if declared(X)} answered True for class members, parameters and finished routines' locals, False for enumeration members and unit names"
type: bug
prio: 25
track: P
status: done
---

# `declared` answers yes for names the scope does not see

Fixed 2027-01-01. The reported case (a routine in another unit's implementation
part) had been fixed already. A wider comparison with fpc found more: members of
classes and records, `var` parameters and locals of a finished routine, and the
parameters of a procedural type were declared; enumeration members, a class
declared after a class, by-value parameters within their routine and the names
of used units were not. The scan now follows scopes (PasCondDeclVisible). Within
a class body or a method's it still asks the loose scan, as members may be meant.
Test: test_declared_sees_what_the_scope_sees, compared with fpc.
