---
slug: feature-cpp17-pack-expansions-in-template-argument-lists
track: C
prio: 10
type: feature
blocked-by: []
created: 2026-12-09
owner: pxx
summary: "C++17 workstream B: CxtSubstArgs expands any type pack pattern (Ts*..., Box<Ts>...) and a non-type pack (Ns...) in a template argument list, and replaces a non-type argument that names a bound parameter (N) with its value. Before, only a plain Ts... expanded and N kept value 0. Row cxx_instantiate gains the case."
status: done
---

# Pack expansions in template argument lists (cxx_template.inc)

This follows `feature-cpp17-template-body-instantiation`, which listed value-pack expansion as not yet done.

The parser leaves a template argument either as a type (kind 1, a pack expansion being a `ctkPack` type) or as an expression node (kind 2, `e...` wrapped in `cnkPackExpand`). `CxtSubstArgs` now handles each form:

- **A type pack pattern `P...`** expands once per element of the pack `P` mentions, with that element standing for the pack (`CxtPackIdx`). So `Ts*...` becomes `int*, long*`. Before, only a plain `Ts...` expanded.
- **`Ns...`**, where `Ns` is a bound pack of non-type parameters, expands to their values.
- **`N`**, an unqualified name of a bound non-type parameter, becomes its value. Inside an expansion, `Ns` alone becomes the current element. Before, the argument passed through with `CtAVal` 0, so `Foo<N>` inside a template instantiated as `Foo<0>`.

Expressions over a parameter (`N + 1`, `Ns * 2...`) are kept for constant evaluation.

## Test

Row `cxx_instantiate` substitutes `<Ts*..., Ns..., N, double>` under `Ts = {int, long}`, `Ns = {1, 2}`, `N = 7`, and prints `int*`, `long*`, `1`, `2`, `7`, `double`. Built with both fpc and pxx.
