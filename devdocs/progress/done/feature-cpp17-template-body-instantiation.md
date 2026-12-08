---
slug: feature-cpp17-template-body-instantiation
track: C
prio: 10
type: feature
blocked-by: []
created: 2026-12-09
owner: pxx
summary: "C++17 workstream B, at A's request: CxtInstantiateFunc(spec) gives a function template specialization or a class template instance's member function its body. It deep-copies the pattern under the template arguments: substituted types, cloned scopes and decls, non-type parameters as literals, function parameter packs, `e...`, sizeof... and folds expanded. Pack expansions in type lists generalised (const Ts&...). Member templates of class instances specialise under the instance's arguments. Row cxx_instantiate."
status: done
---

# Template body instantiation (cxx_template.inc)

Parent: `feature-cpp17-a-typed-cpp17-frontend-on-libstdcxx`. Workstream A's sema needs it for `cpp_function_templates`, `cpp_class_templates` and `cpp_range_for_containers`.

## `CxtInstantiateFunc(spec): Boolean`

`spec` is one of:
- a function template specialization (`CxtSpecialize`; `CtDPattern` is the template);
- a member function of a class template instance (`CxtInstantiateClass`; `CtDPattern` is the pattern member).

The pattern's definition is the pattern itself, or an out-of-line definition linked to it by `CtDPrev`. Its body is deep-copied under the template arguments: those of the enclosing class instances (a partial specialization's own, when one was chosen) and the function's own. In the copy:

- **Types:** every type in a node (`CtNType`, `CtNType2`, the types of `CtNTArgs`, a trait's type list) is substituted.
- **Scopes and decls:**
  - The parameter scope is cloned under spec's own scope: the instance class, or the template's namespace or class.
  - Every block scope inside it is cloned, along with all their decls (variables, labels, local classes and closure classes, with their bodies and inner scopes), with substituted types.
  - So `CtNScope`, `CtNDecl` and name lookup in the copy find the copies. An initializer node shared by a `cnkVarDecl` and its variable stays shared.
- **Non-type template parameters:** a name referring to one becomes a `cnkIntLit` of the argument's value, typed by the parameter's substituted type.
- **Packs:**
  - A pack of function parameters `Ts... a` becomes the parameters `a#0`, `a#1`, ...
  - `e...` in a kid list (call arguments, initializer lists, `new` arguments) expands once per element, with the pack's types and names standing for that element.
  - `sizeof...(P)` becomes a `size_t` literal.
  - A fold becomes its chain of binary operations (left or right, with or without an init). An empty pack gives `true` for `&&`, `false` for `||` and `void()` for `,`.
- **Dependent qualifiers:** a name with one (`CtNQual = -2`) keeps its spelling, and its `CtNType2` is substituted.

Nothing is analysed. `CtDBody[spec]` and `CtDInner[spec]` are set, and a second call does nothing. Without a definition the result is False, with `CxtWhy`.

## Alongside

- **Pack expansions in type lists:** `CxtSubstList` now expands any pattern that mentions a bound pack (`const Ts&...`, `Box<Ts>...`), not just `Ts...`. `CxtSubstType` reads a pack's current element during an expansion (`CxtPackIdx`).
- **Member templates of class instances:** `CxtSpecialize` uses the member template's own pattern, under the instance's arguments (`CxtPushEnclosing`).

## Test

Row `cxx_instantiate` builds four patterns as the parser leaves them, instantiates them, and dumps each body with what lookup finds for every name in the copy:
- a value parameter (`scale<double, 3>`);
- a parameter pack with `sizeof...`, a fold and `a...` (`sum<int, long>`);
- an out-of-line member of a class template (`Box<int>::get`, whose `v` is found as the instance's field);
- a template without a definition (refused).

Built with both fpc and pxx. The g++ check is end to end, through workstream A's rows, once sema lands.

## Not yet

- Expanding a value pack (`Ns...`) as a template argument.
- A pack expansion outside a kid list (e.g. in a base-specifier list or a lambda capture list).
- Default arguments of the pattern's parameters are cloned with them, but not re-checked.
