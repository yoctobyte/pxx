---
slug: bug-n-arithmetic-on-int-annotated-names-wraps-silently-past-64-bits
title: "Arithmetic on int-annotated names wraps silently past 64 bits, where passing or storing such a value raises"
track: N
type: bug
prio: 35
status: backlog
owner: ""
created: 2026-12-31
found-by: pxx nilpy
tags: [nilpy, silent-wrong-answer, owner-question]
blocked-by: []
summary: "`b: int = a * 129` past 2**63 is a negative number; handing the same value to an `int` parameter raises OverflowError. python-chess (64-bit bitboards annotated int) cannot run."
---

```python
def f(a: int, c: int):
    b: int = a * c
    return b
print(f(0x0101010101010101, 129))      # CPython 9331882296111890817, pxx -9114861777597660799

b: int = 0x0101010101010101 << 7       # CPython 9259542123273814144, pxx -9187201950435737472
c: int = 1 << 63                       # both 9223372036854775808
```

An `int` annotation is a 64-bit slot by decision
(`decide-nilpy-bigint-vs-64bit-cells`, and the table in
`docs/targets/nil-python.md`). Two things do not go together with that:

1. A value that is too large raises `OverflowError` when it is passed to an
   `int` parameter or stored from an unannotated name, but `+`, `*` and a shift
   by a literal between `int` names wrap without a word. Raising there too
   (a `jo` behind the instruction, as `{$Q+}` does) would make it one rule.
2. python-chess keeps bitboards, `Bitboard: TypeAlias = int`, that use all 64
   bits. Every board with a piece on h8 is past the slot, so the library cannot
   run with annotations read as declarations.

The first is a cost question (a check on every typed operation), the second a
question of what an annotation in a LIBRARY means; both are the owner's.
