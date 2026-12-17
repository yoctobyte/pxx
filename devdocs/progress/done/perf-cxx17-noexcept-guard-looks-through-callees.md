---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: the noexcept guard elision now infers that a callee cannot throw from its own body (std::min, basic_string::_M_is_local), not only from a noexcept declaration; basic_string::max_size and capacity lost their guards
---

# The noexcept guard looks through callees

The first guard elision (perf-cxx17-noexcept-guard-only-where-the-body-may-throw)
took a callee as non-throwing only if it was declared noexcept or was a
destructor. basic_string::max_size calls std::min, and capacity calls
_M_is_local. Neither is declared noexcept, so both kept their guards. A
callgrind profile of llvm ADTTests, with all of lib/Support and the ADT
objects rebuilt, still showed pxx_cxx_noexcept_enter and try_leave at 39%
of APIntTest.SolveQuadraticEquationWrap.

Fix: compiler/cxx_eh.inc CxgEhNothrowFn. A function not declared noexcept
counts as non-throwing when it is:
- not virtual (an overrider may throw),
- not a constructor (mem-initializers are outside the body),
- has a body that passes the same whitelist walk.
The answer is memoized per decl. A recursion in progress counts as may-throw.

A string push_back loop went 3.43 s -> 2.33 s (6.52 s before either
change). No guards are left in that unit.

Test: test/cpp17/noexcept_guard_looks_through_callees_that_are_not_noexcept.
It checks that terminate still happens two calls down, and through a
recursive or a virtual callee.

Constructors too. CxgEhCtorNoThrow checks a constructor's mem-initializers,
the default construction of each base and class member it leaves
implicit (CxgEhDefaultNoThrow), and its body. A noexcept constructor that
passes drops its guard, and a constructor that is not declared noexcept
but passes counts as a non-throwing callee. `allocator () noexcept { }`,
`__normal_iterator (const _Iterator &) noexcept`, `atomic (int)` and the
vector and unique_ptr constructors each had a guard frame.
