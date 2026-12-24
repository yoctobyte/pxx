---
slug: bug-cxx17-walks-over-base-classes-stop-at-32-or-64-levels
track: C
prio: 60
type: bug
status: done
created: 2026-12-24
owner: claude-dupwt
summary: "std::tuple of 66 elements did not compile; destructor and copy questions stopped at 32"
---

# Walks over base classes stop at 32 or 64 levels

std::tuple with n elements is a chain of n base classes. The walks over bases
and members had depth guards of 32 or 64: an element past 65 gave "no viable
function for a call to `P` (at `_M_head_impl`)", and past 32 "needs a
destructor" and "copy is not trivial" were answered no. The 18 class walks go
to 1024 now (CXX_CLASS_DEPTH); expression walks keep their guards.

Found through llvm's CSKYTargetParserTest.cpp, which passes 145 arguments to
testing::Values.

Test: cpp17/long_tuple.
