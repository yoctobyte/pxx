---
slug: bug-n-a-list-index-past-32-bits-is-cut-to-32-bits
title: "xs[2**32] answers xs[0]: a list index past 32 bits is cut to 32 bits"
track: N
type: bug
prio: 65
status: done
owner: "pxx nilpy"
created: 2027-01-01
found-by: pxx nilpy
tags: [silent-wrong-answer, int, containers]
blocked-by: []
summary: "xs[b], xs[b] = v, xs.pop(b) and xs.insert(b, v) with b = 2**32 act on element 0 without an error; CPython raises IndexError (insert: appends). Slices, find and index are right."
---

```python
def at(b): return [1, 2, 3][b]
print(at(2 ** 32))        # 1; CPython: IndexError
```

`TPyList.at`, `put`, `pop`, `insert` and the like take `i: Integer`, and the
Int64 index is narrowed on the way in. Found while checking integers of any
size; older than that work.

An index past 64 bits raises OverflowError; CPython raises IndexError ("cannot
fit 'int' into an index-sized integer") for `[]`, item stores and `del` of list,
tuple, str and bytes, and ValueError for `chr`.

## Fixed

commit PENDING-COMMIT. The element routines take a NativeInt: no cost on 64-bit
targets (x86-64: the same instruction count). On 32-bit targets an index of
Int64 passes `pyidx_at`, which keeps what needs more than 32 bits out of range.
An int past 64 bits between brackets raises IndexError. Left: `chr(2**63)`
raises OverflowError, CPython ValueError.

## Log
- 2027-01-01 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
