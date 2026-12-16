---
owner: claude-dupwt
status: done
created: 2026-12-16
area: cxx17-frontend
summary: constexpr evaluation has no pointers into constant arrays and no std::initializer_list, and a failed array bound is silently 0
---

`std::max ({sizeof (A), sizeof (B)})` and any constexpr function taking a
pointer (`f (arr)` with `constexpr int arr[]`) do not fold: CxeEval has
integers, and pointers only into string literals (CxeStrTag). A member
array bound that fails to fold is laid out as 0 bytes with no diagnostic.

Effect on llvm: AlignedCharArrayUnion's `char buffer[std::max ({sizeof
(T), sizeof (Ts)...})]` is empty, so SmallDenseMap<unsigned, unsigned> is
8 bytes (g++: 40). Its inline buckets overwrite whatever follows, and
ADTTests' SmallDenseMap/SmallDenseSet/SmallMapVector tests crash (about
130 tests). Expected<T> and others use AlignedCharArrayUnion too.

Needed:
- pointers into constant arrays and initializer_list backing arrays as
  tagged values, like CxeStrTag (node + offset), with +, -, ++, *, [],
  == and < on them;
- std::initializer_list's begin, end and size on such a value, and a
  braced list converted to initializer_list producing one;
- enough of std::max_element (an empty comparator object's operator ())
  for std::max/min (initializer_list);
- a member array bound that does not fold: an error, not 0.

Repro: /tmp/.../lu/ce5.cpp, au.cpp in claude-dupwt's scratchpad (copied
into this ticket's row when fixed).
