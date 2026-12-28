---
summary: "PF = ^TF of a used unit pointed at the TF of the program"
type: bug
prio: 70
track: P
---

# PF = ^TF of a used unit pointed at the TF of the program

**Status: fixed 2026-12-28 (dupwt).** Silent wrong reads: with PF = ^TF above TF in the unit and another array type TF in the program, f^[2] used the program type. The pass that finishes forward pointers looked at the rows of every unit again after each type section; now only at those of the current one, and an array once.
