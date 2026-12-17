---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: every noexcept function pushed and popped an EH guard frame, the trivial accessors too; 45% of llvm APIntTest.SolveQuadraticEquationWrap's instructions (callgrind). Now only where the body may throw
---

# A noexcept guard only where the body may throw

A noexcept function with a body runs pxx_cxx_noexcept_enter and
pxx_cxx_try_leave, so an exception leaving it calls std::terminate. Every
non-inlined noexcept function paid that, including basic_string::size,
max_size, capacity and _M_data. callgrind on llvm ADTTests
APIntTest.SolveQuadraticEquationWrap (30 s with pxx, 2.3 s with g++): 31.6%
of all instructions in pxx_cxx_noexcept_enter, 13.8% in pxx_cxx_try_leave.

Fix: compiler/cxx_eh.inc. CxgEhNoThrow is a strict whitelist walk of the
body. Every node must be of a kind that cannot throw, and every function
called (call, construction, overloaded operator, conversion) must be a
destructor or noexcept by its type. A conditional noexcept(expr) does not
count. These may throw:
- class-typed or static locals, arrays,
- new, throw, try, range-for, lambdas, dynamic_cast,
- calls through pointers, implicit-member assignments,
- a class returned by value.
Constructors keep their guard. A body that passes needs no guard.
CxsMayThrow was not reused because it treats implicit members as
non-throwing.

A string push_back loop: 6.52 s -> 3.43 s. In that unit, noexcept guards
went from 17 to 3.

Test: test/cpp17/noexcept_function_that_cannot_throw_has_no_guard_one_that_can_terminates.
It checks that terminate still happens through callees, throws and
pointer calls. Both compilers pass it.

Not addressed: pxx's runtime does not call a std::set_terminate handler.
It prints its own message and aborts. Seen while writing the test.
