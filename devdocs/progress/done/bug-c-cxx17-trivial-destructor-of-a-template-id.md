---
title: "C++17: __has_trivial_destructor of a template-id was false (gcc vec::pop returned void for std::pair)"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: is_trivially_destructible<std::pair<...>>

`CxrTrivDtor` did not resolve a template-id to its instance class, so
`std::pair<edge, edge>` had no class and counted as not trivially
destructible. gcc's `vec<T>::pop` returns
`conditional<is_trivially_destructible<T>::value, T &, void>::type`, which
became void, so `edge_pair e = edges.pop ()` was "no viable function for a
call to `pair`" (tree-call-cdce.cc:1090, tree-vect-loop.cc).

Both files compile now.

Test: `test/cpp17/trivial_destructor_of_a_template_id.cpp` in the `--cxx17`
row.
