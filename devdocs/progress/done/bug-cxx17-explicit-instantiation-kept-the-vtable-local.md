---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: template class X<A>; did not export X<A>'s vtable for the extern template units
---

CxsExplicitInstances marked an explicitly instantiated class's members, not the class, and CxgVtHome treats any template instance's vtable as vague linkage: a local copy. Units that see `extern template class opt<bool>;` (CxgVtExternal) name the vtable and found no definition: ~100 undefined vtables for llvm::cl::opt<bool/int/std::string> in ADTTests and SupportTests, which construct opt through its constructor template. The class is now marked and its vtable exported (not in an anonymous namespace or a function), and emitted with any of its members even when this unit constructs none and the class has no key function (CommandLine.cpp's opt<int> and opt<std::string>).

Checked across two units (the row is one): a.cpp with `extern template struct Opt<int>;` calling a constructor template, b.cpp with `template struct Opt<int>;`, g++-linked. latest-807251e6f7: undefined vtable; now 8 10 like g++.

Test: cpp17/explicit_instantiation_definition_exports_the_vtable.
