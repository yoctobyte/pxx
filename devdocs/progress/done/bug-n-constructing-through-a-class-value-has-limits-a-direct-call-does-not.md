---
track: N
prio: 40
type: bug
status: done
owner: ""
created: 2026-12-22
found-by: pxx nilpy session
tags: [nilpy, classes, dataclass]
blocked-by: []
summary: "A class reached as a value (`self.Inner(..)`, `k = C; k(..)`) cannot be constructed with more than 4 parameters, and a @dataclass constructor's defaults are not known there, so omitting one raises TypeError. Both loud."
---

# Constructing through a class value has limits a direct call does not

```python
@dataclass
class Cfg:
    a: int
    b: str = "z"
k = Cfg
print(k(1))        # CPython: Cfg(a=1, b='z')    pxx: TypeError, takes 2 but 1 given
```

- PyClassRefNew / PyClassRefNewKw (pyeval.pas) hold the arguments in a
  four-element array and dispatch on n = 0..4.
- The generated dataclass constructor records no defaults in its signature
  (ProcParamHasDefault): the direct call fills them from PyDcDefaultNode. An
  int, float or None could be baked; a str, an expression and a factory need a
  run-time store or call.

Nested classes made this reachable from ordinary code: `self.Cfg(1)` is a call
through a class value, `Outer.Cfg(1)` is direct and fine.

## Fixed (2026-12-23, nilpy batch 8)

A constructor of up to 12 parameters, called with up to 8 positional arguments,
with or without keywords. An omitted dataclass field reaches the generated
constructor as a marked None (PYSIG_DCFIELD_PAY, pydc_omitted) and the
constructor computes the default, so a string, an expression and a factory
work. Past the limits it still raises a TypeError that names them.

Found on the way: the list packed for a `*args` constructor was never released.

## Log
- 2026-12-23 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
