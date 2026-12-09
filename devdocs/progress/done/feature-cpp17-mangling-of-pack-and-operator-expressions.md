---
slug: feature-cpp17-mangling-of-pack-and-operator-expressions
track: C
prio: 10
type: feature
blocked-by: []
created: 2026-12-09
owner: pxx
summary: "C++17 workstream B: the rest of the expression forms libstdc++ signatures use. A pack expansion in an expression (sp), sizeof...(P) (sZ), the conditional (qu), subscripting (ix), and a pack expansion among template arguments, written as an argument pack (J Dp... E). Calls through members, std::declval<T>() and static_cast already worked and are now tested. Row cxx_dependent_mangle grows to 24 symbols equal to g++'s."
status: done
---

# Mangling of pack and operator expressions

Follows feature-cpp17-mangling-of-dependent-signatures.

## Changes

- `cxx_abi.inc`: expressions `cxxeSizeofPack` (sZ), `cxxePackExp` (sp) and `cxxeCond` (qu A B C). A type template argument that is a pack expansion is written as an argument pack holding it, `J Dp<type> E`, as g++ does for `L<Ts *...>`.
- `cxx_abi_bridge.inc`: `CxbExpr` handles `cnkIndex` (ix), `cnkCond`, `cnkPackExpand` and `cnkSizeofPack`. The pack is looked up from the function's parameter scope: a function parameter pack gives fp, a template parameter pack T.

## Test

Row `cxx_dependent_mangle` gains g1 to g10, each equal to g++'s symbol for the oracle:
`_Z2g1IiEDTplcl7declvalIT_EELi1EES0_` (std::declval<T>() + 1), `_Z2g3IJicEEv1LIJDpPT_EE`, `_Z2g4IJiiEEDTsZT_EDpT_`, `_Z2g5IJiEEDTcl1hspfp_EEDpT_`, `_Z2g6I1SEDTcldtfp_1fEET_`, `_Z2g7I1SEDtptfp_1xEPT_`, `_Z2g8IiEDTsclfp_ET_`, `_Z2g9IiEDTqufp_Li1ELi2EET_`, `_Z3g10IPiEDTixfp_Li0EET_` and `_Z2g2IiEDTcl1hfp_EET_`. The row's count is 24. Built with fpc and pxx; abi_mangle, abi_bridge, abi_layout, abi_vtt and the template rows are unchanged.

Still not mangled: fL (parameters of an enclosing function), new/delete/throw, braced initializers (il/tl), fold expressions (fl/fr/fL/fR), and a resolved non-template function name (L_Z...E).
