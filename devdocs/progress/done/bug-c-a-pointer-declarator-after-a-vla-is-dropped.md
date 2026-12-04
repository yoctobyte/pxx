---
slug: bug-c-a-pointer-declarator-after-a-vla-is-dropped
track: C
prio: 55
type: bug
status: done
owner: claude-dupwt
created: 2026-12-04
closed: 2026-12-04
found-by: claude-dupwt, systemd 259 census tail (sd-bus/bus-message.c)
tags: [cfront, vla, declarators]
summary: "`char sig[l + 1], *s = sig;` -- the block-scope VLA arm ended with its own `if comma then Next; Continue`, skipping the loop-tail comma arm that reads the next declarator's stars, so `*s` was not declared ('undeclared identifier s')."
---

# A pointer declarator after a VLA is dropped

The VLA arm in the block-scope declaration loop (cparser.inc) now falls
through to the shared comma arm at the loop tail, as every other
declarator does; the fixed-array code after it became its else-branch.
A plain sibling (`char a[l], t;`) happened to work before because the
declaration's types were still in place; a starred one did not.

Row c_vlasib26 (gcc-identical): VLA then `*s = sig`, VLA then scalars,
sizeof of both VLAs.
