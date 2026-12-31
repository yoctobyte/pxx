---
slug: perf-a-the-clean-up-of-a-routines-managed-temporaries-is-emitted-twice
title: "The clean-up of a routine's managed temporaries is emitted twice, and every statement has temporaries of its own"
track: A
type: perf
prio: 40
status: open
owner:
created: 2026-12-31
found-by: nilpy (mpmath)
tags: size, codegen, variant
blocked-by:
summary: "A routine releases each managed temp in 19 to 22 bytes, once for the normal end and once for the exception, and no temp is used by two statements. In mpmath compiled from Nil Python (29 MB of code) this is most of a large def: Rzeta_simul alone was 558 KB."
---

# What is emitted

`def h(a, b): a.w(b); a.w(b)` has ten temporaries for its two statements. For
each Variant among them the code has

    cmpq $0x6,-0xb0(%rbp); jb +; lea -0xb0(%rbp),%rax; call PXXVarClear

at the end of the routine, and the same again in the part an exception goes
through: about 40 bytes for each temp, whatever the statement does.

# Ideas

- One copy of the clean-up, reached from both ends, with a register or a slot
  that says how to leave.
- Unnamed temps that are done with at the end of their statement can be cleared
  there by the next statement's use of the same slot: a pool for each type.
- A table (offset, kind) and one routine that walks it, for a routine with more
  than some eight of them.

# Done before

2026-12-31: each Variant temp of a def was also set to zero three times at the
start (66 bytes each); now once. mpmath 31.9 -> 29.0 MB together with
`a.w(b)` as one call.
