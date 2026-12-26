---
slug: bug-c-asm-immediate-operand-that-is-not-a-constant-reads-0
track: C
prio: 60
type: bug
status: done
created: 2026-12-26
found-by: poke
tags: [cfront, inline-asm, miscompile, always-inline]
summary: "An \"i\" asm operand that is not a constant (a parameter of an always_inline function) folded to 0 and the asm read $0, with no error: fi(3,4) gave 3 where gcc gives 7. Now refused by name. Inlining always_inline functions, which would make it work, is not done."
---

# A non-constant "i" asm operand silently read 0

CAsmParseOperandSection evaluates an immediate with CEvalConstExpr, which
answers 0 for a name it cannot fold. It now checks CConstExprSawNonConst
(and that the folder reached the `)`), and refuses with "must be an integer
constant expression (pxx does not inline always_inline functions, so a
parameter is not one)".

Test c_asm_immediate_not_constant_fail. The tests and crtl headers that use
"i"/"n"/"I"/"J"/"N" operands still compile.

Still open: inlining always_inline functions so the constant arrives
(Linux's static_branch and friends pass immediates this way). That is the
real fix, and it needs a C inliner that substitutes constants into the
body before the asm is read.
