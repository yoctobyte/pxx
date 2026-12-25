---
summary: "A field declared `list = None` or a class: iterating, indexing it while None raises AttributeError instead of TypeError; `x in o.f` and `o.c.v` segfault"
type: bug
track: N
blocked-by: []
prio: 45
status: backlog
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
