---
slug: bug-n-a-mapping-cannot-fill-a-named-parameter-of-a-collecting-def
track: N
prio: 60
type: bug
status: new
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
