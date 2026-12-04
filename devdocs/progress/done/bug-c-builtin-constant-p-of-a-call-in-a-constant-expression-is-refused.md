---
slug: bug-c-builtin-constant-p-of-a-call-in-a-constant-expression-is-refused
track: C
prio: 50
type: bug
status: done
owner: claude-dupwt
created: 2026-12-04
closed: 2026-12-04
found-by: claude-dupwt, systemd 259 census tail (shared/user-record.c, group-record.c)
tags: [cfront, builtin, constant-expression]
summary: "`_Static_assert(__builtin_choose_expr(__builtin_constant_p(f(x)), f(x), 0) < 64)` was refused ('f is a function -- a constant expression cannot call one'): the constant folder evaluated __builtin_constant_p's operand with calls forbidden. gcc answers 0 for it."
---

# __builtin_constant_p of a call in a constant expression is refused

CEvalConstPrimary's __builtin_constant_p arm now folds its operand with
CConstExprAllowCall set, so a call only marks the operand non-constant and
the answer is 0. The chosen arm of the enclosing __builtin_choose_expr is
then the constant one, and the dead arm already allowed calls. A call
anywhere else in a constant expression is still refused
(c_vla_call_const_fail).

Row c_cpcall26 (gcc-identical).
