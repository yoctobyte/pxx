---
prio: 55
type: bug
status: done
---

# C++17: bases and members leaked when a constructor threw or a destructor returned early

Found and fixed 2026-12-30.

- **A destructor with an early `return`** left all members and bases
  undestroyed, on the normal path, silently. The return now jumps to the
  epilogue (`cxd_tail`).
- **A constructor that throws** destroys the bases and members built so far
  ([except.ctor]/3), also in implicit default, copy and move constructors, with
  virtual bases and after a delegated-to constructor. The prologue counts the
  subobjects in `ehk.i`; `cxeh_sub<mode>_T` switches on it. Nothing is emitted
  when no later step can throw, or with -fno-exceptions.
- **A constructor's function try block** covers the member initializers, and
  its handlers rethrow at their end; the exception used to be swallowed.
- **`new T`** gives the memory back through the matching operator delete when
  the initialization throws ([expr.new]/26).

Tests: test/cpp17/a_throwing_constructor_destroys_its_bases_and_members.cpp,
test/cpp17/constructor_unwinding_and_early_returns_of_destructors.cpp (as g++).
Left: bug-cxx17-a-throw-leaves-temporaries-and-listed-elements-undestroyed.
