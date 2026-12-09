---
slug: bug-cpp17-specialization-chosen-by-default-arguments-at-parse-time
track: C
prio: 5
type: bug
blocked-by: []
created: 2026-12-09
owner: pxx
summary: X<args>::name stayed dependent when X's partial specialization is chosen by defaulted arguments (make_unsigned_t<long>)
status: done
---

# A partial specialization chosen by defaulted template arguments

`std::make_unsigned_t<long>` is `__make_unsigned_selector<long>::__type`, and the
selector's `<_Tp, true, false>` specialization is chosen by two defaulted
arguments (`is_integral<_Tp>::value`, `__is_enum(_Tp)`). The parser matched
the written arguments only, found the primary's (declared-only) scope, and the
name stayed dependent; `std::sort` then failed at bit:387 `__digits`.

Fix: `CpSpecScopeHook` (cxx_parse.inc, agreed with workstream A) lets the
template unit instantiate `X<args>` when arguments were left to their
defaults and no specialization fits the written ones; `CxtInstallParserHooks`
and `CxeInstallHooks` run before parsing (compiler.pas) so the defaults fold.
The evaluator now reads `bc<true>::value` from the instance, not the primary,
and evaluates parenthesised expressions (`cnkComma` with no left operand).

Row: cpp17/template_defaults_sfinae. Still open for the real
make_unsigned_t: a `value` inherited from `true_type` through an explicit
specialization's base (`__is_integral_helper<long> : true_type`).
