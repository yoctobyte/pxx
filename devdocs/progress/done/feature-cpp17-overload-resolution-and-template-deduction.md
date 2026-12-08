---
slug: feature-cpp17-overload-resolution-and-template-deduction
track: C
prio: 10
type: feature
blocked-by: []
created: 2026-12-08
owner: pxx
summary: "C++17 workstream B: overload resolution (compiler/cxx_overload.inc, CxoResolve) and template argument deduction, substitution, specialization and class instantiation (compiler/cxx_template.inc). Checked against g++: 24 overload choices, and 20 deduced specializations by their mangled names."
status: done
---

# Overload resolution and template argument deduction

Parent: `feature-cpp17-a-typed-cpp17-frontend-on-libstdcxx` (workstream B).
The sema contract with workstream A (2026-12-08):

- sema types the argument nodes, then calls CxoResolve with a CtL candidate list;
- template candidates are deduced and specialized inside CxoResolve;
- instantiation is lazy: sema calls CxtSubstType on dependent types under the CxtPushCtx stack.

## cxx_overload.inc

- **Standard conversion sequences:**
  - exact, promotion and conversion ranks;
  - lvalue transformations;
  - qualification conversions;
  - null pointer constants;
  - pointer conversions, including derived-to-base and void*;
  - bool conversions.
- **Reference binding:**
  - direct binding of lvalues and rvalues, and temporaries;
  - array element cv counts as the array's cv.
- **User-defined conversions:**
  - converting constructors and conversion functions;
  - choosing among them is a nested overload resolution;
  - an ambiguous choice is reported as an ambiguous conversion.
- **The implied object parameter:** includes const overloading and ref-qualifiers.
- **Parameter lists:** default arguments (counted from the parameter decls) and the ellipsis.
- **Ranking ([over.ics.rank]):**
  - pointer-to-bool is worse;
  - the nearer base is better;
  - a less-qualified result is better;
  - rvalue binds to rvalue reference;
  - less-cv reference is better.
- **[over.match.best]:** includes non-template over template.
- **Results:** CxoConvKind and CxoConvDecl tell sema how each argument converts.

## cxx_template.inc

- **CxtDeduce:**
  - template arguments that are explicit, deduced or defaulted;
  - forwarding references;
  - array and function decay;
  - top-level cv;
  - cv of reference parameters;
  - template-ids, including from a derived class;
  - trailing function parameter packs;
  - non-deduced contexts.
- **CxtSubstType:** substitutes through the binding stack and expands packs in parameter lists; a template-id with non-dependent arguments becomes its class instance.
- **CxtSpecialize:** a function template specialization's declaration, memoized.
- **CxtMoreSpecialized:** partial ordering of function templates, including the cv tiebreak for reference parameters ([temp.deduct.partial]/9). CxoResolve uses it to break ties between template specializations.
- **CxtInstantiateClass:** a class instance, memoized; its bases and members are cloned with substituted types; bodies are instantiated later, on use.

## Tests

- **Row cxx_overload:** 24 calls are diffed against the overload g++ picks (`test/cpp17/cxx_overload_oracle.cpp` prints them). Two more calls g++ rejects are reported as `refused`: ambiguous, and no viable function.
- **Row cxx_template:** 21 calls (20 distinct specializations, 3 of them chosen by partial ordering) resolve through CxoResolve and print their symbols through the ABI bridge. All 20 are specializations g++ emits for `test/cpp17/cxx_template_oracle.cpp`. One conflicting deduction is refused, as g++ refuses it.

## Not yet

- partial or explicit class specializations;
- CxtInstantiate (function bodies), which waits for cxx_fwd.inc and sema;
- list-initialization sequences;
- access control;
- SFINAE beyond deduction failure;
- class template argument deduction.
