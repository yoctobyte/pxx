---
title: "cxx17: 13 Pascal-driven front-end tests in test/cpp17 no longer compile (names missing from their includes)"
status: open
area: cxx17-frontend
created: 2026-12-22
---

Seen at 7984320fad with a compiler of that tree. These test/cpp17/*.pas
programs include a few compiler/cxx_*.inc files on their own and stop on
undefined names, so the test-core rows using them are red and check nothing:

- abi_bridge, abi_bridge_layout, abi_bridge_vtt: CxtFoldArg, CxtSubstType,
  CxtSubstFailed, CxtDependent, CxtArgsDependent, CxtAliasOf, CxtParams
- cxx_constexpr, cxx_constructible, cxx_instantiate, cxx_overload,
  cxx_sfinae, cxx_traits, cxx_type_traits: CpNestedInPattern, CpError,
  CpDecltypeScopeOf (cxx_overload and cxx_constexpr checked in full)
- cxx_template, cxx_partial_spec, cxx_dependent_mangle: CxtSubstFailed,
  AIntToStr, CpArgsDependent (cxx_template checked in full)

abi_layout, abi_mangle, abi_vtt and ast_model pass. CpNestedInPattern came
in with 025dc764fe or b4b15381e9. Since 2026-12-22 cxx_template.inc also
calls CxsNodeDependent (cxx_sema.inc), which a harness has to supply too.

Fix: one shared stub file the harnesses include, or have them include the
whole front end, so a new cross-file call cannot break them again. The
quick gate does not run these rows.
