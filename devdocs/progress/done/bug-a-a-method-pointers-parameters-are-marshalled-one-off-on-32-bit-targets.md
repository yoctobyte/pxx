---
summary: "arguments of a call through a method pointer were wrong on i386, arm32 and riscv32"
type: bug
prio: 70
track: A
---

# arguments of a call through a method pointer were wrong on i386, arm32 and riscv32

**Status: fixed 2026-12-24 (dupwt).** A call through an `of object` value passes Self first, but the signature it is
classified against does not list Self. The 32-bit backends counted Self as
parameter 0, so each argument was pushed with its left neighbour's class: wrong
Double, Single and Int64 values, and a crash on i386. IR_CALL_IND carries the
Self count in IRC; the parameter index now starts at minus that count (xtensa
too, read but not run). Reported by the seven session, run 29.
