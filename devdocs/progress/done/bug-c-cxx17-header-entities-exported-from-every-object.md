---
title: "C++17: header entities exported from every object (11918 multiple definitions at the cc1 link)"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

Linking cc1 also reported 11918 multiple definitions (919 symbols) besides
the undefined ones. Each object that used one of these defined it, exported:

- a function template instance or a member of a class template instance
  (`finalize<hash_map<...> >`, `wi::fits_to_tree_p<...>`, a defaulted
  `fixed_wide_int_storage<128>` constructor). CxgStorage now makes an
  instance (cdfInstantiated, CtDPattern) local, as an inline function is. An
  explicit specialization (`template <> int twice<int>`) stays exported.
- a namespace-scope const/constexpr variable (`constexpr opt_code
  all_warnings`, `const addr_space_t ADDR_SPACE_SEG_FS`), which has internal
  linkage in C++. If its definition is in a header it is local now.
- a static member the class only declares (`static bitmap_obstack crashme;`):
  it was a C tentative definition in each object, and is extern now.

Test: cpp17/header_entities_linkage (one file; the cross-object part is
checked by the cc1 and generator links and was checked by hand with two
objects against g++).
