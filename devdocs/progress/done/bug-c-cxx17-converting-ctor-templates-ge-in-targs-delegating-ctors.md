---
title: "C++17: converting constructor templates, `>=` in template arguments, delegating constructors (silent), ctor-template C2 mangling (silent)"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: gcc's `build_int_cst (type, 0)`, int to poly_int64

The largest gcc census error group (30 files: "no viable function for a
call to build_int_cst", plus size_int_kind, assign_stack_local,
gen_rtx_fmt_*) came down to four gaps. Two were silent miscompiles.

1. **Converting constructor templates were never implicit conversions.**
   `CxoUser` searched plain constructors only, so `template<typename T>
   S(const T &)` never converted, in any class. Constructor templates are
   now deduced from the source (a synthetic node with its type and
   category, `CxoConvCtorSpec`) and compete as their specialization.
2. **`>=` closed a template argument list** (`poly_int_fullness<sizeof...
   (Cs) >= N>`, "expected `)`"). By [temp.names]/3 only `>` (and `>>`, as
   two) closes the list; the binary-expression loop no longer stops at
   `>=`.
3. **Delegating constructors compiled and did nothing (silent).**
   `P(int a) : P(a, 1) {}` left the object uninitialized: the prologue
   matched mem-initializers only to bases and members. A delegating
   constructor's prologue is now the call to its target.
4. **Constructor template specializations shared a C2 symbol (silent).**
   The C2/D2 variant rebuilt the name without its template arguments, so
   `poly_int<2>::poly_int<int>` and `poly_int<int, long>` were both
   `..C2EDpRKT_` and the call went to the wrong one (garbage values). The
   arguments are kept: `C2IJiEE...`, matching g++. pxx's C stage did not
   reject the two conflicting static prototypes (backlog ticket
   bug-c-conflicting-static-prototypes-accepted).

Also in this batch, is-a.h's `template<> template<> ... is_a_helper
<const gimple *>::test`: a declarator's concrete qualifier now names the
instance even when a partial specialization matches (it went into
`is_a_helper<const T *>`'s pattern and was cloned into every instance:
"ambiguous for a call to test"). An explicit (full) class
specialization stays the class (wi::ints_for<..., VAR_PRECISION>).

Test: `test/cpp17/converting_ctor_template_and_delegating_ctor.cpp` in
the `--cxx17` row. gimple-low.cc now compiles.
