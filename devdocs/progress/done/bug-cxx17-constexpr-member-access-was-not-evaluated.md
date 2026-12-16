---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: obj.m of a constexpr aggregate was never folded: template arguments and array bounds became 0
---

SILENT. CxeEval had no case for member access, so `W<semS.precision>::v` with `constexpr Sem semS = {24, 32};` was 0, and inside `template <const Sem &S>` both `constexpr unsigned tb = S.precision - 1;` used as a template argument and `std::array<T, tb>` were 0 (its run-time value printed right). llvm APFloat's initFromIEEEAPInt<S> made std::array<integerPart, stored_significand_parts> with no element and asserted in operator[]: 115 ADTTests APFloat tests aborted. CxeMember reads a field of a constexpr (or const) aggregate without bases, named directly, through a reference or pointer template parameter, a reference variable, `&x`->m or (*p).m: the braces' element, 0 for one left out. latest-807251e6f7 printed 23 0 0 0 / 0 / 0.

Test: cpp17/member_of_a_constexpr_aggregate_folds_through_a_reference_template_parameter.
