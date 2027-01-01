---
prio: 30
type: bug
track: N
status: done
---
# `if e.args:` and an unnamed exception with two arguments leak

Measured on 2027-01-01, with and without `--threadsafe`, 3,000 rounds each.

- `if e.args: pass` and `e.args` as a statement, where `e` has a class type
  (`except E as e`): 72 bytes for no arguments, 207 for one. `x = e.args` and
  `len(e.args)` leak nothing, and neither does it when `e` is `Any`. A property
  written in Python (`if p.l:`) is fine: it is about `BaseException.GetArgs`,
  which gives its caller a reference.
- `str(ValueError("a", 5))`, `f"{ValueError('a', 5)}"`, `str(OSError(2, "b"))`:
  344 to 394 bytes. With one argument, or with the exception in a variable
  first, nothing leaks. The constructor for several arguments goes through
  `pyexc_setargs`, which gives its argument back, so the result does not count
  as fresh (`ResultExprIsFresh`).

# FIXED 2027-01-01

Test: nothing_left_behind_under_threads. commit PENDING-COMMIT.

## Log
- 2027-01-01 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
