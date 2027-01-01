---
summary: "Pascal: a routine the program declares below a body already replaced the unit's or System's routine in it"
type: bug
prio: 50
track: P
status: done
---
# A routine declared below takes the name of a unit's routine

pxx may call a routine declared further down. That extension now applies only when nothing else has the name: a routine of a used unit, or of System, keeps it until the program's own declaration, as in fpc (ProcIsLate). Silent, also in v458. Tests: `test_a_routine_declared_below_and_a_units_routine`, `test_own_routines_named_like_a_builtin`.
