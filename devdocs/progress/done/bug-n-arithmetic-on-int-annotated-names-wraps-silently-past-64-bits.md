---
slug: bug-n-arithmetic-on-int-annotated-names-wraps-silently-past-64-bits
title: "Arithmetic on int-annotated names wraps silently past 64 bits, where passing or storing such a value raises"
track: N
type: bug
prio: 35
status: done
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

## Measured 2027-01-01 (x86-64, on 1196a2cc34; nothing landed)

The text above is wrong about where it wraps. `+ - * <<` on `int` names are
already exact: inline 64-bit code that goes on to a big integer. The value is
cut when it is STORED in an `int` slot (`PXXPromoToInt64Wrap`, and
`pyvar_to_int` for a boxed one). Those raise `OverflowError` past 2**64 already.
What is silent is the band 2**63 .. 2**64-1, which is kept as a bit pattern on
purpose: `n & 0xFFFFFFFFFFFFFFFF` into an `int` name, then `if n >= 2**63`.

| change | tight integer loop | uforth |
| --- | --- | --- |
| `jo` behind every native typed `+ - * <<` | +0.01% | +0.02% |
| raise for the band as well | 0 (only the big-integer path changes) | stops in its first definition |

Counts are instructions under callgrind; times on the busy machine were 10%
apart for two identical programs. Hardly any typed operation of a program is a
bare machine instruction, which is why the first line is so small.

So the cost is no reason either way. The choice:

- raise from 2**63 on: python-chess stops with a clear error, and so does
  uforth, which relies on the band;
- leave it: uforth runs, python-chess computes with negative bitboards silently;
- let an `int` name hold more than 64 bits, as CPython does: both are right.
  Cost not measured.

## Decided 2027-01-01 (owner)

The sentence "an `int` annotation is a 64-bit slot by decision" above is wrong.
`decide-nilpy-int-promotion-default` covers `: int` too: a machine integer where
the value is proven to stay within bounds, otherwise the type of any size. And
there is to be an option that keeps every int at 64 bits, for small targets.

## Fixed

commit PENDING-COMMIT. `PyAnnIntsAway` (pyclsown.inc) drops `int` annotations
of names, parameters, results and fields before anything is typed, so the
existing inference decides. That inference was wrong in places, with or without
annotations, and is fixed too: a result of a sum (`return a + b`), a module
variable that a def stores to, a name bound to a big number (`big = 5 + M`),
`-(-2**63)`, `x >> 2**70`, and operator methods called by name on a number.

`--native-int` is the option: checked 64-bit arithmetic, no big-int code.

| instructions | before | now |
| --- | --- | --- |
| tight loop, method calls, sieve, recursive fib | | the same (within 0.01%) |
| calls of a nested def, `t = add(t, i)` | 1,377,442 | 3,037,466 |
| uforth `core` (ms) | 2192 | 1997 |
| python-chess, perft | raised OverflowError | 0.68 s (CPython 0.16 s) |

The instruction counts are of the final build (callgrind); the uforth and
python-chess times are of an earlier build of the same branch, and their
"before" is the old compiler with the new library.

python-chess 2.1.0 gives CPython's answers. `range` with a bound from 2**63 to 2**64
ran zero times; it raises `OverflowError` now
(`feature-n-range-and-enumerate-past-64-bits`).

## Log
- 2027-01-01 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
