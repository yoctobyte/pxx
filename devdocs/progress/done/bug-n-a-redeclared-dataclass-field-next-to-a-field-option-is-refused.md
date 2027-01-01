---
slug: bug-n-a-redeclared-dataclass-field-next-to-a-field-option-is-refused
title: a redeclared dataclass field next to field(repr=False) or field(init=False) is refused
track: N
type: bug
prio: 40
status: done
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

## Fixed

2027-01-01, commit PENDING-COMMIT. PySubDcAgain runs before PySubDataFields (not after it, as said above) and gave
up at a `field(..)` with more than a default. It now takes repr=, compare= and
hash= beside one and hands what the new line says of them on (PyDcAgain), so
`k: int = 9` over `k: int = field(default=3, compare=False)` counts again.
init=False and kw_only= in a class that redeclares stay refused.
Test: test_nilpy_dataclass_field_said_again_beside_field_options.

## Log
- 2027-01-01 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
