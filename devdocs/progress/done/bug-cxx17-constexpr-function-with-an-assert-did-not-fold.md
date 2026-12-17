---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: a constexpr function containing glibc's assert did not fold (a string literal in && and a cast to void were refused); llvm TrailingObjects' FixedSizeStorage array bound was an error
---

# A constexpr function with an assert did not fold

glibc's assert in C++ is `(cond && "message") ? static_cast<void> (0) :
__assert_fail (...)`. The constexpr evaluator refused two parts of it:
- the string literal in `&&`, "a string literal": string pointers were
  allowed only where something reads through them;
- the cast to void, "a cast to a non-integral type".

So every constexpr function that asserts failed to fold. llvm
TrailingObjects' `enum { Size = totalSizeToAlloc<Tys...> (Counts...) }`
goes through alignTo and divideCeil, which assert. The `char buffer[Size]`
of FixedSizeStorage<...>::with_counts<...>::type was then the hard
member-bound error (22c53e0fbe), and TrailingObjectsTest did not compile.

Fix: compiler/cxx_constexpr.inc. The operands of &&, || and ! may be
string pointers: only their truth is taken, and a literal is non-null. A
cast to void evaluates its operand and gives 0. An assert that fails still
does not fold, because __assert_fail cannot be evaluated.

TrailingObjectsTest 4/4 and, with pxx's nj6, DirectedGraphTest 5/5 and
SCCIteratorTest 1/1 (in ADTTests relinked from rebuilt objects).

Test: test/cpp17/constexpr_function_with_an_assert_folds.
The published compiler fails on it.
