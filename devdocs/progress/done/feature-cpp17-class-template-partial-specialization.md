---
slug: feature-cpp17-class-template-partial-specialization
track: C
prio: 10
type: feature
blocked-by: []
created: 2026-12-08
owner: pxx
summary: "C++17 workstream B: CxtInstantiateClass chooses among a class template's explicit and partial specializations as g++ does. It matches by deduction and substitution, orders partial specializations ([temp.class.order]), refuses ambiguity, and handles trailing pack expansions (P<H, Ts...>). Row cxx_partial_spec: 11 template-ids pick g++'s specialization, and an ambiguous one is refused."
status: done
---

# Class template partial specialization (cxx_template.inc)

Parent: `feature-cpp17-a-typed-cpp17-frontend-on-libstdcxx` (workstream B).
libstdc++ depends on this throughout: type traits, `tuple_element`,
`__is_*` helpers and allocator traits.

Specializations are the parser's: decls chained through
`CtDSpecFirst`/`CtDSpecNext` with `CtDPattern` (the template), `CtDTArgs`
(the arguments, written in the specialization's own parameters) and
`CtDTParams` (an empty list for an explicit specialization).

## How the choice is made

- **Explicit specialization:** when its arguments equal the requested ones, the instance is that class.
- **Matching a partial specialization ([temp.class.spec.match]), `CxtMatchSpec`:** deduce its parameters from the arguments. Substituting the deduced values back must give the same arguments.
- **Ordering ([temp.class.order]), `CxtSpecAtLeast`:** a specialization is at least as specialized as another when the other matches its arguments with its own parameters replaced by synthesized unique types and values. The chosen one must beat every other match; otherwise the choice is ambiguous and is refused (`CxtWhy`).
- **Instantiation:** members and bases are cloned from the chosen partial specialization, with its deduced arguments in the substitution context. The instance keeps the original arguments, for mangling.

## Packs

- **Deduction:** a trailing pack expansion argument (`Ts...`) deduces from all the remaining arguments.
- **Substitution:** a bound pack expansion spreads into its elements.
- **Flattening:** argument lists are flattened (a kind-4 pack spread) before they are compared or keyed. So `P<int, char, long>` matches `P<H, Ts...>` whether the arguments arrive packed or spread.

## Test

Row `cxx_partial_spec` declares the same templates as `test/cpp17/cxx_partial_spec_oracle.cpp`. Each specialization declares its own `static void id(...)`, and the test prints that member's symbol for each template-id.

- **Covered:** S (primary, `<T,T>`, `<T*,U>`, `<T*,T*>`, explicit `<int,char>`), P (variadic primary, `<H, Ts...>`, `<H, H>`, including `P<>` falling back to the primary) and V (a non-type `<0, T>`).
- **Result:** all 11 symbols are ones g++ emits for the oracle, and `A2<int,int>` (two equally specialized matches) is refused.

## Not yet

- non-type parameter packs and packs that are not trailing;
- deducing from an argument that is itself a pack expansion (partial ordering of two variadic specializations);
- default template arguments of the primary filling a shorter template-id;
- SFINAE in specialization arguments (`enable_if`).
