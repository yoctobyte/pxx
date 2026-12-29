---
track: N
prio: 40
type: bug
status: done
---

# A set or dict drops an object that is equal to another but hashes differently

```python
class T:
    def __init__(self, v): self.v = v
    def __eq__(self, o): return self.v == o.v
    __hash__ = object.__hash__          # by identity; or: return id(self)
a = T(1); b = T(1)
print(len({a, b}), len({a: 1, b: 2}), b in {a}, b in [a])
```

CPython prints `2 2 False True`, Nil Python `1 2 True True`. No error, an
element is lost. `__hash__ = object.__hash__` beside a value `__eq__` is a
common idiom (nodes of a graph, handlers, widgets).

Cause, `compiler/builtin/pylib.pas`: `PySetFind` walks a set of up to
`PYIDX_MIN` elements with `PyVarEq` alone, and its index probe, `PyDictFind` and
the second dict probe ask only `PyVarEq` once a slot is met. Two hashes that
share a slot are taken for the same key, so in a dict it depends on the size of
the table.

CPython compares the stored hash first and calls `__eq__` only when it is equal.
Hashing the stored element again on a hit gives the right answer but calls the
user's `__hash__` more often than CPython does, and doubles the cost of every
hit on a dataclass key. Storing the hash (or 32 bits of it beside the slot index)
also saves the `__eq__` calls for slots that only collide.

Related: a tuple, list, dict or bytes subclass with a `__hash__` of its own (its
hash is used since batch 112).

## Fixed

CPython's rule: a hash decides before `__eq__` is asked. commit 7b901ea097.

## Log
- 2026-12-29 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
