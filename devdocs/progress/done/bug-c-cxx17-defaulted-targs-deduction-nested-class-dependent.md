---
title: "C++17: P = vec<T> deduces against a defaulted A; a class nested in a template makes a typename dependent"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: gcc's vec_alloc (vec<T> *&) and hash_map::iterator

1. **vec_alloc.** `template <typename T> void vec_alloc (vec<T> *&v, ...)`
   against `vec<int *, va_heap, vl_ptr> *`: P's argument list, written
   with its trailing defaults left out, was shorter than A's, and
   `CxtDeduceArgs` required equal lengths. It now accepts a shorter P. The
   specialized signature (defaults filled in) is compared to A as before,
   so `V<T>` still does not take `V<int, long>`. The failure was "no
   viable function for a call to vec_alloc" in symbol-summary.h and
   ipa-reference.cc.
2. **hash_map::iterator.** `explicit iterator (const typename
   hash_table<hash_entry>::iterator &)`: hash_entry is a class nested in
   hash_map's pattern, but the parser's `CpTypeDependent` did not treat
   it as dependent. The typename was therefore bound once to the
   pattern's hash_table<hash_entry>, and no instance's argument matched
   ("no viable function for a call to iterator", hash-map.h:302, 8 census
   files). The parser now uses the same test as the sema
   (`CxtNestedInPattern`, moved into cxx_parse.inc as `CpNestedInPattern`).

Test: `test/cpp17/default_targs_deduction_and_nested_class_dependent.cpp`
in the `--cxx17` row.
