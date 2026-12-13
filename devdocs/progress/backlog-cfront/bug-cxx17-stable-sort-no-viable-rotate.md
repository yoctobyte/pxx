---
title: "C++17: std::stable_sort finds no viable std::rotate (stl_algo.h:2477)"
status: open
owner: claude-pxx
area: cxx17-templates
created: 2026-12-13
summary: "`std::vector<int> v{3,1,2}; std::stable_sort(v.begin(), v.end());` fails: `no viable function for a call to rotate` in __merge_without_buffer (`_BidirectionalIterator __new_middle = std::rotate(__first_cut, __middle, __second_cut);`). Pre-existing (frozen 2c6e6c7652 too); found while writing the sort-runaway test."
---

Probably the overload set of std::rotate (the iterator-tag dispatch
`_GLIBCXX_BEGIN_INLINE_ABI_NAMESPACE(_V2)` rotate in std::_V2, found via
`using _V2::rotate`?) or its return type. Reduce from the four-line repro.
