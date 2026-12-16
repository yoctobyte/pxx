---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: a constexpr call taking const T & failed to fold: an array bound became 0, a template argument 0
---

SILENT. Binding an integral argument to a reference parameter wraps it in a cast to the reference type, and CxeEval refused every cast to a non-integral type, so no constexpr function taking `const T &` ever folded: std::max (2, 12), std::min, any user function. A failed array bound is left unevaluated and laid out as 0 bytes, with no diagnostic (`struct S { char a[std::max (2, 12)]; }` had sizeof 0), and `T<std::max (4, 7)>::v` was 0. A cast to a reference to an integral or enum type now evaluates to the operand's value. latest-807251e6f7 printed 0 0 0 0 0 0 for the row.

Not fixed here: pointer parameters and std::initializer_list (`std::max ({a, b})`) still fail to fold, so llvm AlignedCharArrayUnion (`char buffer[std::max ({sizeof (T), sizeof (Ts)...})]`) is still 0 bytes and SmallDenseMap 8 bytes instead of 40; see the backlog ticket. A failed array bound should also become an error rather than 0.

Test: cpp17/constexpr_call_with_const_reference_parameters_folds.
