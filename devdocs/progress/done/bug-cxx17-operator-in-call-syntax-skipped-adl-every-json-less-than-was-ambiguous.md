---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: operator< (a, b) in call syntax got no ADL and saw an instance's hidden friends; every nlohmann json a < b was ambiguous
---

# operator in call syntax skipped ADL: every json `a < b` was ambiguous

basic_json::less_general calls `operator< (lhs_type, rhs_type)` on two
`detail::value_t` values. g++ finds `detail::operator< (value_t, value_t)`
by ADL on the enum. pxx had two problems:

- CxsCall gave no ADL to a callee whose name starts with `operator`, so the
  detail function was never a candidate.
- Ordinary lookup returned basic_json's hidden friend operator<s (the
  per-instance copies CxtInstFriends places in the namespace). They took the
  enums through basic_json's converting constructor, and three of them tied.

So every `json a < b` failed to compile (unit-same-number-types and others).

Fix (compiler/cxx_sema.inc):
- An operator name in call syntax goes through CxsAdlCands like any
  unqualified call.
- CxsAdlCands drops an instance's friend copy from the ordinary-lookup set
  ([namespace.memdef]/3). It still counts it as found, and ADL through its
  own class brings it back.

Test: test/cpp17/operator_function_call_syntax_finds_the_enum_operator_by_adl
(g++: 0 1; the published compiler: ambiguous).
