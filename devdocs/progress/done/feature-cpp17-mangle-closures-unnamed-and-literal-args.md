---
slug: feature-cpp17-mangle-closures-unnamed-and-literal-args
track: C
prio: 10
type: feature
blocked-by: []
created: 2026-12-08
owner: pxx
summary: "C++17 workstream B, part 3: the cxx_abi.inc mangler also writes lambdas, unnamed types, typed and address template arguments, noexcept function types and template-dependent array bounds, as g++ does. Row abi_mangle grows from 54 to 66 g++-checked symbols."
status: done
---

# Mangling closures, unnamed types and typed template literals

Parent: `feature-cpp17-a-typed-cpp17-frontend-on-libstdcxx` (workstream B).
Follows `feature-cpp17-itanium-name-mangler`.

- **Closure types** (`cxnLambda`):
  - written `Ul<params>E[n]_`, numbered per signature within one context;
  - a closure in a variable's or data member's initializer has that variable as its context and is written as `<data-member-prefix>` (`3lamM`, `1S1pM`);
  - a closure in a function body is a local name (`_ZZ3lc4vENKUlvE0_clEv`).
- **Unnamed types** (`cxnUnnamed`): written `Ut_`, `Ut0_`, ...
- **Literal template arguments:** the literal's type is mangled as a full type, so enums (`L9tree_code2E`), scoped enums and null pointers (`LPi0E`) are written correctly.
- **Address template arguments:**
  - `CxaArgAddrOf` writes `XadL_Z<encoding>EE`;
  - `CxaArgRefTo` writes `L_Z<encoding>E`.
- **noexcept function types:** `DoF..E` (`CxaTNoexcept`).
- **Template-dependent array bounds:** `CxaTyArrayDep`, written `RAT0__T_`.

Test: row `abi_mangle`. The cases sit at the end of
`test/cpp17/abi_mangle.pas`; their twins are at the end of
`test/cpp17/abi_mangle_oracle.cpp`.

Still not handled:

- `decltype` and expressions in signatures (`DTplfp_Li1EE`);
- `fp_` parameter references;
- `TL` template-parameter depth;
- covariant thunks.
