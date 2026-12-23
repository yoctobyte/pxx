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

## What it takes (2026-12-23)

The store is the small half: an AN_ASSIGN to an AN_FIELD of a class where the
class or a subclass has the dunder becomes a pylib call that looks it up in the
RTTI, as the frozen-dataclass guard already does (`PY_ASSIGN_UNGUARDED` is the
raw form). The reads are the larger half. `a.x = 4` makes the pre-pass declare a
FIELD x, which a static read then takes, though the dunder put the value in
`self[k]`. So a class whose `__setattr__` never stores raw (no
`super().__setattr__`, `object.__setattr__`, `__dict__`) must get no fields from
stores, and its reads go to `__getattr__`. Until then the compiler warns.
