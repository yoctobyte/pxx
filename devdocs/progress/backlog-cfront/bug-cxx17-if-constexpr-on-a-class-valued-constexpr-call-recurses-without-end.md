---
title: "C++17: an if constexpr condition that calls a member of a class-valued constexpr call does not fold; a template recursion it ends runs out of memory (fmt FMT_COMPILE: ostream-test, compile-test)"
status: open
area: cxx17-frontend
created: 2026-12-22
---

```cpp
#include <cstdio>
#include <cstddef>
struct sv { const char *p; size_t n; constexpr size_t size () const { return n; } constexpr char operator[] (size_t i) const { return p[i]; } };
struct CS { constexpr operator sv () const { return sv {"ab{}", 4}; } };
template <size_t P, typename S> constexpr int tail (S fmt);
template <size_t P, typename S> constexpr int step (S fmt) { constexpr auto str = sv (fmt); return (str[P] == '{') * 10 + tail<P + 1> (fmt); }
template <size_t P, typename S> constexpr int tail (S fmt) {
  if constexpr (P != sv (fmt).size ()) return 1 + step<P> (fmt);
  else return 0;
}
int main () { std::printf ("%d\n", tail<0> (CS ())); }
// g++: 14. pxx: grows without bound (4 GB in ~20 s)
```

This is fmt's compile.h: parse_tail stops on `if constexpr (POS !=
basic_string_view<Char> (fmt).size ())`. Even `fmt::format (FMT_COMPILE
("{}"), 42)` runs away, so every test using FMT_COMPILE does: ostream-test
(format_abstract_compiles), compile-test. On seven, ostream-test reached
19.4 GB in 102 s; the earlier "timeouts" under plexus's 8 GB cap were this.

Diagnosis (2026-12-22):
- The clone-time pruning in CxiNode0 skips conditions with a call
  (CxiHasCall, on purpose: calls are unresolved then). Sema's cnkIf then
  evaluates the condition with CxeEval, which fails: "a member of an
  object that is not a constant", at CxeMember for `(*this).n` inside
  sv::size (). `this` is the result of `sv (fmt)`, a class prvalue from a
  constexpr call (the conversion function). The evaluator holds
  integers, and a class object only as the node that initialized it
  (CxeObjectInit); a class value returned from a call has none. Both
  branches are kept, and tail<P + 1> recurses for ever.
- In real fmt the conversion is `compile_string_to_view<Char> (s)`
  returning `{s, N - ...}`, so the value comes from a call with
  arguments: an initializer node alone (no frame) is not enough.
- Also tried: an empty-class parameter (fmt, the CS object) evaluated
  as an empty braced object in CxeObjectInit. Right but not sufficient
  (the failure is one level further in); reverted.

Needs: class-valued results in the constant evaluator (an object value
with its fields, from a constexpr function's return), at least for
members read right away (`f ().size ()`). Separately, a cheap guard:
an instantiation depth limit for function templates (gcc's 900) would
make this an error instead of exhausting memory.
