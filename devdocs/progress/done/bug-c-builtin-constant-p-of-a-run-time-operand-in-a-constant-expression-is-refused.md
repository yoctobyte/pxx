---
title: "C: __builtin_constant_p of a run-time operand in a constant expression was refused"
status: done
owner: claude-dupwt
prio: 80
area: cfront
---

nouveau's PUSH_ASSERT (include/nvif/push.h), used by every PUSH_MTHD, is
`static_assert(__builtin_choose_expr(__builtin_constant_p(a), (a), 1), b)`,
where `a` is usually a run-time expression such as `_p->cur - _p->bgn`. The
constant folder's __builtin_constant_p arm folded the operand and then
required `)`, but the folder stops at `->`: "expected ')'". That broke 40
files in the GPU-driver census (feature-nodisx-linux-gpu-drivers-built-by-pxx),
all of nouveau's copy engines and most of its display code.

Fix (cparser.inc, CEvalConstPrimary): when the folder stops inside the
operand, the operand is not a constant there. The answer is 0, as gcc's is,
and the rest of the operand is skipped balanced. All 40 files now compile.

Test row c_bcprt26 (gcc's output): static_asserts with run-time and constant
operands, and enum constants built on __builtin_constant_p.
