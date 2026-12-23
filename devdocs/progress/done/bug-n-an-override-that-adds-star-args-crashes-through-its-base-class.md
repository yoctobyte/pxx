---
slug: bug-n-an-override-that-adds-star-args-crashes-through-its-base-class
track: N
prio: 65
type: bug
status: done
owner: ""
created: 2026-12-23
tags: [nilpy]
blocked-by: []
summary: "`class Q(P)` overriding `m(self, p, q=1)` with `m(self, p, q=1, *rest, **kw)`: called through a receiver typed P the caller passes P's arguments and Q.m reads two that were never passed. SIGSEGV. Measured 2026-12-23 on 3af01babba."
---

# An override that adds *args or **kwargs crashes through its base class

```python
class P:
    def m(self, p, q=1):
        return p, q
class Q(P):
    def m(self, p, q=1, *rest, **kw):
        return p, q, rest, sorted(kw.items())
def go(x: P):
    return x.m(2, 1)
print(go(Q()))     # SIGSEGV; CPython (2, 1, (), [])
```

Check an override that adds a defaulted parameter as well: the same gap, if
PyOverrideAwareDefault does not cover it.

## Fixed

Wider than reported; five separate faults:

- Even `q = Q(); q.m(2, 1)` crashed: the base's method was an OVERLOAD
  candidate and won on the argument count. A Python def now hides the inherited
  ones (`UMthHidesInherited`).
- An override with another count, a `*args`/`**kwargs`, or other names for
  keywords in the call cannot be called with the base's argument list.
  `PyOverridesVary` finds such families and sends the call to the run-time
  dispatcher, which reads the signature of the method it found. This covers the
  defaulted extra parameter (`n(self, p, extra=3)` printed a stack address).
- `m(self, *a, **kw)` over `m(self, p, q=1)` has the same COUNT, so the override
  took the base's parameter types: its tuple was an int.
- The dispatcher could not call a collecting method; it goes through the bound
  value now, at most 8 positional arguments. An object result of a NilPy def
  leaked there, for every method.
- `r.m()` with no arguments on a collecting method crashed, override or not: the
  empty packs were never made.

Tests: test_nilpy_an_override_with_other_parameters,
test_nilpy_a_collecting_method_called_with_nothing,
test_nilpy_an_override_called_at_run_time_does_not_leak.

## Log
- 2026-12-23 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
