---
prio: 60
type: bug
status: done
---

# C++17: covariant returns, base/derived pointer comparison and while-condition variables

Found and fixed 2026-12-30 with programs compared to g++.

- **`M *clone() const override`** called through a base of M that is not at
  offset 0 returned an unadjusted pointer: a crash or wrong fields. The return
  class was not given to the vtable engine when it is the class being laid
  out, and the emitter had no covariant thunk (`_ZTc...`). Still not recorded:
  a return class derived from the class that declares the function.
- **`derived == base`** on pointers compared the raw addresses: false for the
  same object when the base is not at offset 0. Both go to the base now.
- **`while (T t = ...)`** did not destroy t when the condition was false, and
  left its unwinding entry registered.

Tests: test/cpp17/covariant_returns_and_comparisons_through_a_second_base.cpp,
test/cpp17/condition_variables_of_loops_and_a_mix_of_library_uses.cpp (as g++).
