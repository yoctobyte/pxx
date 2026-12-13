---
title: "C: __builtin_isinf / isfinite / signbit / isless... and __builtin_huge_val were undeclared"
status: done
owner: claude-dupwt
area: c-frontend
created: 2026-12-12
summary: "FIXED 2026-12-13. libstdc++'s <cmath> lowers std::isinf, isfinite, signbit and the comparison macros to gcc builtins, and numeric_limits<double>::infinity() to __builtin_huge_val. The C stage knew only __builtin_isnan and __builtin_inf, so googletest's gtest-all.cc failed with 'call to undeclared function'. All are now lowered in the parser to comparisons on hidden double locals, each argument evaluated once: isinf, isfinite, isgreater, isgreaterequal, isless, islessequal, islessgreater, isunordered, signbit (f, l), huge_val (f, l), inf (f, l); __has_builtin answers 1. Known gap: signbit of a negative NaN answers 0 (a comparison cannot read a NaN's sign). fpclassify and isnormal are not done; nothing here calls them yet. Test test/cpp17/cmath_classification_builtins_reach_the_c_stage.cpp."
---
