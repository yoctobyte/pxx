---
prio: 45
type: bug
status: backlog
---

# C++17: a throw leaves temporaries and listed elements undestroyed

What is left of the constructor-unwinding ticket (done 2026-12-30). g++ cleans
these up and pxx does not:

1. **Temporaries and by-value arguments**: `f(std::string(40, 'x'))` where f
   throws leaks the string. Registering every temporary costs time in all code
   that makes them; only the ones followed by a call that may throw need it.
2. **A braced aggregate**: `A a = { T(1), T(2) };` with the second throwing
   leaves the first.
3. **`new T[n]{a, b}`**: the listed elements and the memory (the
   default-constructed ones after them are covered).
4. **A union's constructor** that names a member (`U() : a() { throw 1; }`):
   g++ destroys `a`.
5. A destructor's function try block does not cover the members' destruction.
