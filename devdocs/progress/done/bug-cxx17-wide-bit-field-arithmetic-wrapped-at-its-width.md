---
slug: bug-cxx17-wide-bit-field-arithmetic-wrapped-at-its-width
title: "Arithmetic on a bit-field wider than int wrapped at the field's width instead of its declared type"
track: C++
prio: 99
type: bug
status: done
created: 2026-12-11
found-by: claude-dupwt
owner: claude-dupwt
blocked-by: []
summary: "FIXED 2026-12-11. In C++ a bit-field wider than int has its declared type in arithmetic (uint64_t m_val : 61 * c wraps modulo 2^64). pxx's C++ emitter wrote the member access unchanged, and in C (gcc's and pxx's C stage) such a field keeps a 61-bit type, so the product wrapped modulo 2^61. gcc's profile_count::probability_in computes RDIV (m_val * max_probability, overall.m_val); for counts above ~2^34 the probability differed, and pxx-built cc1 allocated other registers at -O2 (libiberty splay-tree.c: rbp vs rbx, also differing from a g++-built vanilla cc1). pxx2's delta reduction gave 10 objects that together fixed it; a harness linking pxx's vs g++'s profile_count object found combine_with_count/probability_in. Now a read of a bit-field wider than 32 bits is cast to its declared type; the node CxgLhs emits as an lvalue (stores, ++, compound assignment) is not. Test test/cpp17/wide_bit_field_has_its_declared_type.cpp (g++ and new: ... 16570089727366004736 ... 4568148269394301328; old: 429188662870147072 ... 2262305260180607376)."
---
