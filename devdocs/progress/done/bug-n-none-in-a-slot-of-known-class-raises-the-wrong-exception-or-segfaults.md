---
summary: "A field declared `list = None` or a class: iterating, indexing it while None raises AttributeError instead of TypeError; `x in o.f` and `o.c.v` segfault"
type: bug
track: N
blocked-by: []
prio: 45
status: done
---

# None in a slot of known class: the wrong exception, or a segfault

Found 2026-12-25 with batch 78. A field or parameter whose class is known at
compile time (`n: list = None`, `c: C = None`) holds a nil pointer for None.
Printing, truth, `is None` and `len()` are right since batch 78. Left:

    class B:
        def __init__(self, n: list = None): self.n = n
    b = B()
    for x in b.n: pass     # AttributeError; CPython TypeError "'NoneType' object is not iterable"
    b.n[0]                 # AttributeError; CPython TypeError "... is not subscriptable"
    b.n.append(1)          # AttributeError, right, but the text has no attribute name
    1 in b.n               # SIGSEGV; CPython TypeError
    b.c.v                  # SIGSEGV for a field `c: C = None`; CPython AttributeError

The method calls go through PXXNilRef (IRWrapNilChk, ir.inc), whose hook pylib
now sets to PyNilRefRaise. A field read has no nil check at all, and the `in`
helpers in pylib read the list without looking.

## Ways

- `in`: a nil test in pylib's contains helpers for TPyList, TPyDict, TPyBytes.
- iteration and subscripts: the frontend knows which of the three it emits, so
  it can pass a reason to the check.
- field reads: a check costs a compare per read. Measure it first, or turn
  SIGSEGV at an address below 64 KB into the exception.

## Log
- 2026-12-26 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.

## Done, 2026-12-26 (batch 78)

- `in`, iteration, subscripts, slices, and the builtins that take a list raise
  CPython's TypeError; a checked call names its method (PyNilMeth).
- A field read has no check. pylib's SIGSEGV handler (PyFault) turns an access
  below 64 KB into AttributeError, without the field's name.
- The same handler turns a full stack into RecursionError. When the heap's code
  was running it gets 64 KB more and then returns into the raise.
- Every other bad access still ends the program.
