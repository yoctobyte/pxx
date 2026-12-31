---
slug: bug-n-a-redeclared-dataclass-field-next-to-a-field-option-is-refused
title: a redeclared dataclass field next to field(repr=False) or field(init=False) is refused
track: N
type: bug
prio: 40
status: backlog
owner:
created: 2026-12-31
found-by: nilpy2
tags: [nilpy, dataclass]
blocked-by:
summary: "duplicate dataclass field" at compile time when a base or the class itself uses repr=, compare= or init=
---

```python
from dataclasses import dataclass, field

@dataclass
class A:
    n: int
    k: int = field(default=3, compare=False)

@dataclass
class B(A):
    n: int = 5

print(B(), B(4))        # CPython: B(n=5, k=3) B(n=4, k=3)
```

pxx: `error: Nil Python: duplicate dataclass field n`. Without the option on `k`
it works.

PySubDcAgain writes the `__init__` of a class that redeclares a field, but only
where the decorator is a bare `@dataclass`. PySubDataFields runs first and gives
a class with field options `@dataclass(repr=False, eq=False)`, with its methods
written out, so PySubDcAgain leaves it alone.
