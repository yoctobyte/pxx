---
slug: feature-cpp17-abi-bridge-from-the-cxx-ast
track: C
prio: 10
type: feature
blocked-by: []
created: 2026-12-08
owner: pxx
summary: "C++17 workstream B: compiler/cxx_abi_bridge.inc gives any decl of the frontend's model (cxx_ast.inc) its g++ symbol. The frontend calls CxbSymbol(d, variant), CxbVtableSymbol and CxbTypeinfoSymbol. A signature the ABI unit can't spell yet sets CxbErr instead of producing a wrong name."
status: done
---

# The bridge from cxx_ast.inc to cxx_abi.inc

Parent: `feature-cpp17-a-typed-cpp17-frontend-on-libstdcxx` (workstream B).

## The mapping

The bridge maps every decl in a scope chain to one CxaName, and every
interned Ct type to one Cxa type. Both are memoized.

- **Function bodies:** a function body, and any block inside it, maps to the function's `cxnLocal` node, so local statics mangle as `Z..E`.
- **Closures:** a closure class becomes a `cxnLambda`. Its signature comes from its `operator()`, its number from `CtDSeq`, and its context from `CtDLambdaCtx`. A variable or member context gives the data-member prefix `M`.
- **Unnamed classes:** become `cxnUnnamed` (`Ut_`).
- **Function decls:**
  - constructors, destructors and operators (by spelling) become raw ABI names;
  - conversions become `cv<type>`;
  - static or anonymous-namespace entities at namespace scope get internal linkage (`L`).
- **Template specializations:** mangle the signature of the template's pattern, with ctkTParam written as T_, and append their own `CtDTArgs`.
- **Unchanged names:** extern "C" names and `::main` are not mangled.
- **ABI tags:** `CtDAbiTags` become ABI tags; a namespace's tags are inherited by its members.
- **Discriminators:** `CtDDisc` gives the local-entity discriminator.

Parser conventions it relies on (confirmed by workstream A, 2026-12-08):

- operator CtDName is 'operator' + its spelling;
- conversions carry cdfConv, with the target as the return type;
- constructors and destructors carry cdfCtor / cdfDtor;
- the anonymous namespace is named '';
- a closure's call operator is the 'operator()' in its CtDInner;
- extern "C" entities carry cdfExternC.

## Test

Row `abi_bridge` (test-core): `test/cpp17/abi_bridge.pas` builds 19 decls
through cxx_ast.inc's constructors, the way the parser does, and diffs their
symbols against `abi_bridge.expected`. 17 of those lines are also lines of
`abi_mangle.expected`, and the abi_mangle row checks those against g++.
The other two are the C names `cfun` and `main`.

## Not yet

- **dependent types and `decltype` in signatures:** these set `CxbErr`;
- **template parameters of depth > 0:** written as if at depth 0;
- **literal operators.**
