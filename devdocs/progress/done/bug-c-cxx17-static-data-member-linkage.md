---
title: "C++17: static data member linkage (in-class and instance members exported twice; out-of-class without initializer not emitted)"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

- A static data member initialized in its class, or one of a class template
  instance, was emitted as an exported definition in every object that used
  it. gcc's genmatch and gencfn-macros links failed with multiple definitions
  of `pointer_hash<void const>::empty_zero_p` and
  `simple_hashmap_traits<...>::empty_zero_p`. CxgGlobal now gives such members
  internal linkage, as CxgStorage gives in-class member functions. An
  out-of-class definition of a plain class's member (cdfDefined) stays
  exported.
- `int *C::ptr;` (an out-of-class definition without an initializer) was not
  rooted, because the root loop skipped cdfStatic, which static members carry.

Test: cpp17/static_data_member_linkage (the duplicate case needs two objects;
the generator links check it).
