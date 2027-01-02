---
summary: "C: `f = time` or a table with `time` in it was refused (`undeclared identifier 'time' used as value`)"
type: bug
prio: 30
track: C
status: done
---
# `time` as a function value

<time.h> has it as `__crtl_time` behind a function-like macro. Test: `c_time_as_a_function_value`.
