---
track: N
prio: 30
type: feature
blocked-by: []
summary: "A genexpr's elements are built EAGERLY and then walked by a cursor, so single consumption is right but an INFINITE genexpr still cannot be expressed and side effects all happen at construction. True laziness means a TPyIter whose mapping is the element expression."
status: done
---

# A genexpr should be lazy, not materialised-then-walked

Split out of [[bug-nilpy-a-generator-expression-is-not-consumed-once]] when the
observable half landed (2026-08-15). Consumption is now correct:

```python
g = (x for x in [1, 2])
print(next(g), list(g))     # 1 [2] — right
```

What is still eager is the BUILD:

```python
def naturals():
    n = 0
    while True:
        yield n
        n += 1

g = (x * 2 for x in naturals())   # hangs: every element is built first
```

...and side-effect ordering: `(print(x) for x in xs)` prints everything at
construction, where CPython prints nothing until the first `next`.

## The shape a fix probably takes

`map`/`filter`/`zip`/`enumerate` are already lazy `TPyIter` cursors, so a
genexpr wants to BE one rather than to gain a second lazy mechanism: build a
`pyiter_map` over the source with the element expression as the mapping, and a
`pyiter_filter` for an `if` clause.

The element expression is a token SPAN, and turning a token span plus its free
names into a callable with its captures bound is exactly what the lambda lifter
does (`PyLambdaBodyIsLiftable`, `PyCompileLambdaBody`, `pyboundfn_*`). So the
plausible route is to reuse it rather than write a third mechanism — and its
existing fallback (the shape it declines to lift keeps the eager path) is a
ready-made safety net for whatever the lifter cannot take.

A multi-`for` genexpr (`(x for a in aa for x in a)`) needs a nested cursor;
check whether that is worth the first slice or should keep the eager path.

## Gate

`.npy` diffed against CPython: an infinite source with `next` and
`itertools.islice`-shaped consumption; side-effect ORDER (`print` inside the
element expression); a filter clause; a genexpr over a genexpr; one capturing
an enclosing local that CHANGES between construction and consumption (CPython
binds the outermost iterable eagerly and everything else late — that asymmetry
is the subtle part); plus every shape
`test_nilpy_genexpr_is_consumed_once.npy` already covers, unchanged.

## Done 2026-12-23: any(), all() and next() directly over a genexpr

They stop at the element that decides (PyCompStop in pyparser.inc), so side
effects and an infinite source are right there, and any/all build no list. What
is left is a genexpr that is bound to a name, returned or passed to a function:
still built whole at that point.

## Fixed 2026-12-23

`PySubGenExprs` (compiler/pysub.inc) writes a genexpr that is bound, returned,
looped over or handed to a def of the program as the nested generator it means.
One handed to a builtin that uses it up (sum, join, sorted) stays with the
parser; next, any and all already stopped early. Still built at once: one
directly in a class body, inside a lambda or another comprehension, or passed to
a method, `zip` or `map`.

Found on the way and fixed: `g = (x for x in xs); return g` returned a number;
`for a, b in zip(..)` read any operand as a list (a set, range or map gave no
iterations, a generator crashed); `xs += range(3)` did nothing and `xs += gen()`
crashed; `for x in it: yield x` on one line was refused.

## Log
- 2026-12-23 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
