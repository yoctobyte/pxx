---
prio: 55
type: bug
status: backlog
---

# C++17: a throw during construction destroys only named locals and array elements

The frontend registers a cleanup (lib/cxxrt, pxx_cxx_cleanup_push) for each
named local with a destructor, and since batch 233 for the elements of an array
under construction. g++ also cleans up these, and pxx does not:

1. **Bases and members of a constructor that throws** ([except.ctor]/3).
   `struct H : B1, B2 { T a, b; H() {} };` with b's constructor throwing: B1's,
   B2's and a's destructors never run. The same for a throw in the body, and for
   a class whose constructor is implicit or an aggregate built from a list.
2. **A delegating constructor's body that throws**: the object is complete once
   the target returned, so its whole destructor runs.
3. **`new T` whose constructor throws** ([expr.new]/26): the matching operator
   delete is not called (a class's own one included), so the memory leaks.
   `new T[n]{a, b}`: the listed elements and the memory are not covered either;
   the default-constructed ones are.
4. **Temporaries and by-value arguments**: `f(std::string(40, 'x'))` where f
   throws leaks the string.

A shape for 1: one cleanup object per constructor with a progress counter,
stored after each subobject, and one unwinding function that switches on it and
falls through the destructors in reverse order. Constructors whose later steps
cannot throw (CxgEhCtorNoThrow) need none of it.

Probe: test/cpp17/a_throwing_element_constructor_destroys_the_elements_before_it.cpp
has the array forms.
