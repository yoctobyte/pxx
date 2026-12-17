---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: (a.*pmf)(args) returning a class by value omitted the hidden result pointer; llvm checkedAdd and the other CheckedArithmetic tests crashed
---

# A member function pointer call returning a class passed no result slot

CxgCall's `(o.*pmf) (args)` / `(p->*pmf) (args)` branch cast pmf.p to the
right signature, `void (*)(A *cxret, A *this, ...)`, but built its argument
list from the adjusted object alone. The result slot that `pre` carries,
which every other branch passes first, was missing. The callee took the
object as its result and the next argument as `this`. llvm's checkedOp,
`(ALHS.*Op) (ARHS, Overflow)` returning an APInt, segfaulted in all 9
SupportTests CheckedArithmetic tests.

Fix: compiler/cxx_emit.inc CxgCall puts `pre` ahead of the object
argument in the member-pointer branch.

Test: test/cpp17/member_function_pointer_call_returning_a_class_passes_the_result_slot.
It covers .*, ->*, a virtual target and the result as a temporary. The
published compiler crashes on it.
