---
slug: bug-c-cxx17-a-throw-leaks-the-temporaries-of-its-full-expression
title: "C++17: a throw inside a full-expression never destroys the temporaries already made in it"
track: C
prio: 40
type: bug
status: open
owner: ""
created: 2026-12-30
found-by: claude-cxx
summary: "`f(R(1), R(-1))`: the second argument's constructor throws, and the first temporary is never destroyed (g++ destroys it: [except.ctor]/2). The same for by-value, const-ref and forwarded arguments and for temporaries anywhere in an expression. Exception paths only: a leak, plus destructor side effects that never happen. nlohmann json's allocator test 'parse() survives a failing allocation at every point' fails on it (std::map::emplace(S(...), S(...)) under a failing allocator). In v457."
---

# Repro

    #include <cstdio>
    static int live = 0;
    struct R { int v; R(int x) : v(x) { if (x < 0) throw x; live++; }
               R(const R &o) : v(o.v) { live++; } ~R() { live--; } };
    static void take2(R, R) {}
    static void ref2(const R &, const R &) {}
    int main() {
      try { take2(R(1), R(-1)); } catch (int) {} std::printf("%d\n", live);
      try { ref2(R(1), R(-1)); } catch (int) {} std::printf("%d\n", live);
    }

g++: `0 0`. pxx: `1 2`.

# What is known

- Temporaries are destroyed at the end of the full-expression by emitted
  code after it; nothing registers them with the runtime's cleanup chain
  (pxx_cxx_cleanup_push) while the expression runs, so unwinding skips
  them.
- A fix: push a cleanup for each temporary with a non-trivial destructor
  right after it is constructed and pop it where it is destroyed normally;
  temporaries made conditionally (`?:`, `&&`, `||` operands) need a flag
  or their own push/pop inside the branch. It touches nearly every C++
  function, so it wants a full C++17 row, the llvm canaries and the
  gcc 15 build before landing; it was left for after the 31 Dec release.
- Locals (`R a = R(2), b = R(-2);`) are right: their cleanups exist.

# Fixed (30 Dec, after the freeze; lands after the RC pin)

- Full-expression temporaries get an unwind record once constructed
  (CxgFTPush); their normal destruction drops it (pxx_cxx_cleanup_drop).
- Namespace-scope dynamic initializers now destroy their temporaries in
  their block (they never did; with the records, dead stack records stayed
  on the chain and the next drop crashed).
- A named return value built in the caller's slot (NRVO) is destroyed
  when the function throws: json's parse () leaked its half-built result.
- json unit-allocator 11/11, SAME as g++.
