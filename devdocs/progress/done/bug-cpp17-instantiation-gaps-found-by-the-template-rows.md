---
slug: bug-cpp17-instantiation-gaps-found-by-the-template-rows
track: C
prio: 10
type: bug
blocked-by: []
created: 2026-12-09
owner: pxx
summary: "C++17 workstream B: four gaps that frank-user's --cxx17 template rows hit. Instantiation dropped a ctor's mem-initializers. A template's array bound T items[N] was not folded. A value template argument from a template-id had no type, so mangling wrote L?8E. A non-type parameter's default was not used in deduction. Type-parameter defaults were also read from CtDType, where only hand-built templates keep them; the parser uses CtDBody. Rows cxx_instantiate and cxx_template (24 symbols equal to g++'s) cover them."
status: done
---

# Instantiation gaps found by the end-to-end template rows

Reported by frank-user (workstream A) from `cpp_modern_basics`, `cpp_range_for_containers` and `cpp_function_templates` through `--cxx17`.

1. **Mem-initializers dropped.** The parser stores a node in `CtNList` of a ctor body's `cnkCompound` (a `cnkCompound` of `cnkMemInit`), of `cnkNew` (the placement call) and of `cnkRangeFor` (the declaration). `CxiNode` cloned them as lists. They are now cloned as nodes.
2. **`T items[N]`.** The parser leaves a non-literal bound as `CtTN = -2 - node`. `CxtSubstType` now folds it under the context (`CxtArrayBound`), and `CxtDependent` counts such an array as dependent.
3. **`Vec<int, 8>` mangled `L?8E`.** `CxtCompleteArgs`, called by `CxtSpecialize` and `CxtInstantiateClass`, folds value arguments and gives them their parameter's type. It also fills missing trailing arguments from defaults.
4. **`scaled(4)` with `int Scale = 10`.** Deduction now takes a non-type parameter's default from `CtDBody`, folded under the arguments so far. Type defaults come from `CtDType` (hand-built) or `CtDBody` (parser; `CxtTypeDefault`). Explicit value arguments are folded.

`CxtFoldArg` now folds a name of a bound non-type parameter without the evaluator hook.

## Test

- `cxx_instantiate`: `template<class T, int N = 4> struct Arr { T items[N]; T first; Arr(T v) : first(v) {} }` as the parser leaves it. `Arr<int>` gets the argument 4, `items : array 4 of int`, and a ctor whose mem-initializer `first(v)` resolves `v` to the instance's parameter.
- `cxx_template`: `scaled(4)`, `scaled<int, 3>(4)` and `Vec<int, 8>::id` give `_Z6scaledIiLi10EET_S0_`, `_Z6scaledIiLi3EET_S0_` and `_ZN3VecIiLi8EE2idEv`, as g++ emits. The row's count is now 24.

Built with fpc and pxx; the other template and bridge rows are unchanged.
