---
slug: bug-n-a-mapping-cannot-fill-a-named-parameter-of-a-collecting-def
track: N
prio: 60
type: bug
status: done
owner: ""
created: 2026-12-23
tags: [nilpy]
blocked-by: []
summary: "`def f(p, *r, **k)` called as `f(**{'p': 7})`: 'not enough arguments to f (parameter p has no default)' at compile time. With a default, `def f(p=1, *r, **k)` silently answers (1, (), {'p': 7}); CPython (7, (), {}). The mapping only goes to the collector. Measured 2026-12-23."
---

# A **mapping cannot fill a named parameter of a def with *args and **kwargs

```python
def f(p, *r, **k):
    return p, r, k
print(f(**{"p": 7}))     # CPython (7, (), {})
```

With a default on p it compiles and is silently wrong:

```python
def f(p=1, *r, **k):
    return p, r, k
print(f(**{"p": 7}))     # (1, (), {'p': 7}); CPython (7, (), {})
```

## Fixed

`PyPackStarArgs` binds a call with a `**mapping` by name: a parameter no written
argument fills comes from the `*xs` list, else its key is taken out of the
collected dict (`pykw_take`), else its default, else TypeError. The collector
gets what is left; without a collector anything left is an unexpected keyword.
`PyStarFillFromMapping` (methods, constructors) is rewritten on the same
helpers, so a duplicate raises there too and `*xs` may stand before `**d`.

Fixed with it, same call shapes:

- `super().m(*args, **kw)` was refused ("expected expression").
- A constructor or method taking `**kw` alone refused `*xs`.
- `super().__init__(...)` in an exception class whose Python base has its own
  `__init__` only stored the message: the base's fields stayed unset. More than
  one argument, or `*args`, was refused.
- A call dispatched at run time (`PyMakeDynMethCall`) refused `**mapping`.

## Log
- 2026-12-23 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
