---
slug: bug-c-every-freestanding-object-carries-the-pascal-runtime-helpers
title: "Every freestanding C object carries pxx's runtime helpers, about 37 functions it never calls"
track: C
prio: 40
type: bug
status: rainy-day
created: 2026-12-28
found-by: pxx2
owner: ""
summary: "A -ffreestanding --emit-obj of any C file defines pxx's runtime routines (PXXAlloc, PXXFree, PXXStrAppend, PXXObjRelease, __pxx_va_arg_agg and its a64/cross32 variants, setjmp, ...) as local functions, one function section each. A C kernel object calls none of them. Linked into Linux tinyconfig they come to most of 12.7 MB of executable code: .text.PXXAlloc alone is 1.26 MB over 660 objects. Harmless since 9f7a45ca24 put them in .text (they were orphans past _etext before, which hung boot attempt 25), but the kernel image's text is several times gcc's. Wanted: an unreferenced runtime routine in a freestanding object is not emitted, as the unused runtime head already is (.discard.pxx.head, c_freestanding_unused_runtime_head_is_discarded)."
---

# Every freestanding C object carries pxx's runtime helpers

## What

`pxx --emit-obj -ffreestanding x.c` for a two-function C file writes 39
function sections: the two functions, and 37 pxx runtime routines that the C
code never calls. Every Linux object built by pxx has the same 37.

Measured on the tinyconfig vmlinux from boot attempt 25 (t64bp on seven): 19150
executable sections besides `.text`, 12,711,274 bytes in total. The largest:

| section | bytes |
|---|---|
| .text.PXXAlloc | 1,264,802 |
| .text.__pxx_va_arg_agg | 539,864 |
| .text.PXXStrAppend | 450,518 |
| .text.__pxx_va_arg_agg_a64 | 433,263 |
| .text.PXXObjRelease | 362,347 |
| .text.__pxx_va_arg_cross32 | 297,482 |

(gcc's kernel text, for comparison: the whole kernel is "2167K kernel code" in
the gcc boot log.)

## Why it matters

Before 9f7a45ca24 these were `.text.<name>` orphan sections placed after
`_etext`, and mark_rodata_ro made them non-executable. They are in `.text`
now, so the kernel runs, but each object carries about 19 KB of dead code on
average (12.7 MB over 660 objects).

## Direction

The runtime head is already dropped when unreferenced (`.discard.pxx.head`).
The same rule for each runtime routine: emit it only when something in the
object references it. A routine that only other unreferenced routines call
goes too.

## Not in scope

Hosted objects: there the runtime is linked once from the shared runtime, or
the routines are used.
