---
slug: bug-cpp17-enable-if-on-non-type-template-parameter-not-sfinae
track: C
prio: 5
type: bug
blocked-by: []
created: 2026-12-09
owner: pxx
summary: typename enable_if<cond, bool>::type = true on a non-type template parameter never removed a candidate (pair/optional ctors ambiguous)
status: done
---

# enable_if on a non-type template parameter

`template<class U, typename enable_if<C<U>, bool>::type = true>` is
libstdc++'s way of choosing between implicit and explicit constructors (pair,
optional, tuple). Deduction folded the default value but never substituted
the parameter's own type, so `enable_if<false>` did not fail and both
constructors stayed viable ("ambiguous call to pair").

Fix: `CxtDedFinish` substitutes a value parameter's dependent type; a failure
is a substitution failure.

Row: cpp17/template_defaults_sfinae. Still open for pair/optional: conditions
that call constexpr static member function templates
(`_PCCP::template _ConstructiblePair<U1, U2>()`).
