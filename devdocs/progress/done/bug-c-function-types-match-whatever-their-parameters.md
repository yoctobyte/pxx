---
summary: "C: _Generic and __builtin_types_compatible_p took int (*)(long) and int (*)(long long), or void (*)(char *) and void (*)(const char *), for one type and picked the wrong arm"
type: bug
prio: 45
track: C
status: done
---
# Function types match whatever their parameters

Each C signature now has its result and parameter types as text (CSigRetKey, CSigParKey), and both features compare that
(CSigsMatch). A part the front end cannot describe, a pointer to an array for one, and a parameter list that is not known
match anything, as before. A function pointer variable, member, result or cast now has its function type in _Generic.
`typeof(long long *)` keeps its rank too.

Tests: `c_function_types_are_told_apart`, `c_function_types_of_compatible_declarations`. Left: on 32-bit targets crtl's
size_t is `unsigned long` where gcc has `unsigned int`.
