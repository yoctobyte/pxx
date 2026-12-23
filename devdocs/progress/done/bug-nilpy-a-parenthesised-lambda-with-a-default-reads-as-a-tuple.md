---
track: N
prio: 30
type: bug
blocked-by: []
summary: "`ap((lambda x, y=2: x), 1)` twice, with `def ap(f, *a): return f(*a)`, is refused at `f(*a)`: 'expected expression'. Without the parentheses or the default it works."
status: done
---

# A parenthesised lambda with a default reads as a tuple

    def ap(f, *a): return f(*a)
    print(ap((lambda x, y=2: x), 1))
    print(ap((lambda x, y=2: x), 1))

Probably the argument scan that types `f` from its call sites counts the comma
of the lambda's header as a tuple's (the return-type scan had the same fault,
see `tupLamHdr`).

## Fixed

`PyTupleParenAt` skips a lambda's header, and `PyTupleParenAhead`, which knew,
asks it. Test: test_nilpy_a_parenthesised_lambda_is_no_tuple.

## Log
- 2026-12-23 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
