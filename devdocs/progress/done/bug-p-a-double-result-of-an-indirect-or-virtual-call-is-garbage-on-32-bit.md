---
summary: "On i386 and arm32 a Double or Single result of a virtual call or a call through a procedural variable was garbage"
type: bug
prio: 90
track: P
---

# On i386 and arm32 a Double or Single result of a virtual call or a call through a procedural variable was garbage

**Status: done 2026-12-28 (dupwt).** A routine returns a float as bits in eax:edx (r0:r1) and the caller moves them to xmm0 (d0). Only the direct call did that; behind the others the value was whatever the float register held last, which is often the right one (the last thing the callee computed). Now one routine per back end, behind every kind of call: I386FloatResult, Arm32FloatResult. Every compiler before this has it. Found by running all Pascal tests on the 32-bit targets (test_an_expression_evaluator).
