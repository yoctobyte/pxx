---
track: N
prio: 45
type: feature
blocked-by: []
summary: "A class's own `__setattr__` is never called: `o.x = v` stores the field, silently."
---

# `__setattr__` is ignored

    class A(dict):
        def __setattr__(self, k, v): self[k] = v
    a = A(); a.x = 4; print(a)      # {} here, {'x': 4} in CPython

Nothing in the compiler or pylib asks for the dunder (only
`object.__setattr__(self, ..)` is known, as the raw store). Wanted: a store to an
attribute of a class that has one (its own or inherited) calls it, statically and
through a variant (`pydynattr_set`), and inside it `super().__setattr__` /
`object.__setattr__` / `self.__dict__[k] = v` store for real. `__delattr__` is the
same question.
