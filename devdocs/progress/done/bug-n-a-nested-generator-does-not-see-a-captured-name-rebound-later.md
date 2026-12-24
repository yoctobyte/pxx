---
track: N
prio: 30
type: bug
status: done
owner: ""
---

# A nested generator does not see a captured name rebound later

    def f():
        k = 5
        def g():
            while True: yield k
        it = g()
        k = 50
        return next(it)        # 50 in CPython, 5 here

A plain nested def reads such a name through a cell (`PyPromoteCellSym`); a
generator copies its captures when it is made (`PyMarkGeneratorProc`,
`ProcGenParamCnt`). The copy should be of the cell. A generator expression that
`PySubGenExprs` turned into a nested generator behaves the same.

## Fixed

2026-12-24, PENDING-COMMIT. PySubGenCells (compiler/pysub.inc): a captured name
that is bound again after the generator is made, or that the generator declares
nonlocal, is read and written through closures over the def's cell. `nonlocal`
in a nested generator crashed or wrote a copy before. Three more came up:

- a generator with more than six values, captures counted, crashed when the
  captures took it over; `*args` was refused. PySubGenWide passes them in a tuple.
- any nested def with `*args`, or called with a keyword or a spread, got 0 or
  None for the names it captures (PyBindKwArgs and PyStarForwardCall counted
  them as parameters).
- `[k for k in ..]` in a nested def hid a captured k from the rest of its body.

Tests: test_nilpy_a_nested_generator_sees_a_name_bound_again,
test_nilpy_a_generator_takes_any_arguments,
test_nilpy_a_nested_def_with_star_args_captures.

## Log
- 2026-12-24 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
