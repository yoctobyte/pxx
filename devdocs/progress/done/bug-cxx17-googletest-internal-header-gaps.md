---
title: "C++17: googletest's gtest-internal.h did not parse (FlatTuple, IndexSequence, typename ::)"
status: done
owner: claude-dupwt
area: cxx17-frontend
created: 2026-12-12
summary: "FIXED 2026-12-12. Every ninja test unit stopped at gtest-internal.h:1233 \"expected a declarator\", the end of namespace testing, after a misparse inside it. Seven gaps, each with a reduction that matches g++: (1) a base's injected class name through the derived class, `typename FlatTuple::FlatTupleBase::Indices` and the mem-initializer `FlatTuple::FlatTupleBase (...)` (CpBaseOfTemplate); (2) the in-class body skipper took `B<I> (x)... {` for more initializers and ran to the end of the file; (3) the parser dropped the `...` after a mem-initializer, which is now a cnkPackExpand expanded where the body is cloned; (4) a base pack over a non-type pack (`EB<I>...`) had no length, because CxiTParam looked I up from CxiCurScope, the global scope while bases are substituted, instead of CxiBaseScope. The instance kept one bogus base, and CxgNeedsDtor recursed exponentially; (5) `using type = IS;`, the injected class name, made `IS<1, 2>::type` and an inherited `M0::type` take the primary's typedef, a non-class (CpNamesInjected); (6) an expression pattern over a value pack, `IS<I..., (K + I)...>`, was not expanded, and its elements now take the pack element's type, else the pack's declared one (CxtPackElemType); (7) `typedef typename ::std::vector<T> C;` read `typename` as a scope name. Tests: base_named_through_the_derived_class, pack_expanded_bases_and_initializers_over_a_value_pack, injected_name_alias_and_value_pattern_expansion."
---

A bare `<gtest/gtest.h>` unit compiles after this. The ninja test units are
the next census.
