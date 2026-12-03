---
title: "C: a stale non-constant flag made a dead ?: arm live in a constant expression"
status: done
owner: claude-dupwt
prio: 80
area: cfront
---

FreeBSD's `ilog2(n)` is `__builtin_constant_p(n) ? ilog2_const(n) : ilog2_var(n)`,
and ilog2_var is a `_Generic(...)(n)` call. The constant folder skips the dead
arm (CEvalConstDeadArm), but only when it reads the condition as constant. It
decided that from CConstExprSawNonConst, which nothing reset. An earlier inline
function (ttm_device.h's ttm_manager_type:
`BUILD_BUG_ON(__builtin_constant_p(mem_type) && ...)`, a typedef array
dimension) left the flag True. i915's file-scope `[ilog2(1 << 0)] = "hevc"` in
gt/sysfs_engines.c then evaluated the _Generic arm: "undeclared identifier
'_Generic' used as value". The census row was reported by the pxx peer.

Fix (cparser.inc, CEvalConstTernary): the flag is measured from False for the
ternary's own condition, and the outer value is ORed back afterwards.
Test row c_tnstale26 (gcc's output).
