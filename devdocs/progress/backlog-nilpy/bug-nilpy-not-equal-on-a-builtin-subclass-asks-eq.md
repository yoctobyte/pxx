---
track: N
prio: 12
type: bug
blocked-by: []
summary: "A class over tuple with only `__eq__`: `!=` in CPython is tuple's own `__ne__`; here it is the opposite of `__eq__`."
---

# `!=` on a class over a builtin

    class V(tuple):
        def __eq__(self, o): return self[0] == o[0]
    [V((1, 2))][0] != V((1, 9))     # True in CPython, False here
