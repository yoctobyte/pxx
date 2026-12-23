---
slug: bug-n-a-discarded-list-or-sorted-of-an-iterator-leaks
title: "`list(iter(xs))` or `sorted(gen())` as a statement of its own leaks its result"
track: N
type: bug
prio: 25
status: backlog
owner:
created: 2026-12-23
found-by: pxx nilpy
tags: [nilpy, leak]
blocked-by:
summary: The result of list()/sorted() over an iterator is never released when the call is a bare statement; `x = list(..)` is fine.
---

    def e(q):
        yield 1
    o = {"a": [1, 2]}["a"]
    while True:
        list(e(o))          # about 2 blocks per pass; `x = list(e(o))` leaks none

`list(iter(o))` and `sorted(e(o))` leak the same way, `for v in e(o): pass` and
`next(e(o))` do not. Measured with `-dPXX_ALLOC_CENSUS` and
tools/assert_no_leak.sh. Old: `~/pxx-frozen/latest` of 2026-12-23 has it too.
