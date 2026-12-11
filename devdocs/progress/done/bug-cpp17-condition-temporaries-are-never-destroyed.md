---
title: "C++17: a condition's class temporaries are never destroyed"
status: done
owner: claude-dupwt
area: cxx17-frontend
created: 2026-12-10
summary: "FIXED 2026-12-11. if conditions were fixed earlier by CxgCondText (the value in a local, temporaries flushed); while, do, for (condition and step) and switch still emitted the expression in the C header, so its temporaries were never destroyed (a leak per iteration). Now a loop whose condition or step makes class temporaries is lowered to for (;;) { if (!cond) break; body; cxcontN: step; } (do: body, label, condition), and a switch stores its value in a temporary first, flushing the temporaries. test/cpp17/else_if_chain_flat.cpp prints its destructor count again (g++ and pxx: 5). Test test/cpp17/loop_condition_temporaries_destroyed.cpp (g++ and new: live=0 made=54, old: live=54)."
---

# C++17: `if (Guard (x).is (2))` never runs `~Guard`

A class temporary made in an `if` condition (and, per the same comment, a
loop header's) is never destroyed. g++ destroys it at the end of the full
expression, the condition.

```cpp
static int dtors;
struct Guard { int v; explicit Guard (int x) : v (x) {} ~Guard () { dtors++; }
               bool is (int x) const { return v == x; } };
int f (int x) { int r = 0; if (Guard (x).is (2)) r = 20; else r = 1; return r; }
int main () { f (2); f (3); std::printf ("%d\n", dtors); }   // g++ 2, pxx 0
```

`CxgStmt` in `compiler/cxx_emit.inc` drops them on purpose: "temporaries of
a condition or a loop header: not destroyed (yet)". It is the same on
ad9b9f091f, so `else if` flattening (cdbc2c2535 and later) did not cause it.
`test/cpp17/else_if_chain_flat.cpp` has a `Guard` link and leaves its
destructor count unprinted until this is fixed. Print it again when this
item is done.

A fix destroys the condition's temporaries once the condition's value is in
a local: before the branch taken, or at the end of the if statement if a
branch can leave by `return`/`break`, because the value is already computed
by then.
