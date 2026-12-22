---
title: "C++17: <cmath>'s std::isfinite/fpclassify reach the C backend as undeclared __builtin_isfinite/__builtin_fpclassify"
status: done
owner: claude-pxx
area: cfront
created: 2026-12-13
summary: "jsoncpp json_value.cpp and json_writer.cpp, compiled --cxx17, stop at link of the emitted C with `call to undeclared function: __builtin_fpclassify` / `__builtin_isfinite`. cparser knows __builtin_isnan (x != x) only; the other classification builtins (isfinite, isinf, isinf_sign, isnormal, fpclassify, signbit) are missing."
---

libstdc++'s <cmath> defines std::isfinite(double) as
`__builtin_isfinite(__x)` and std::fpclassify as
`__builtin_fpclassify(FP_NAN, FP_INFINITE, FP_NORMAL, FP_SUBNORMAL,
FP_ZERO, __x)`. gcc folds these inline; pxx's C frontend has only
__builtin_isnan (cparser.inc, `x != x`).

Repro: a C++ file calling std::isfinite(1.0) and std::fpclassify(0.0);
also C (`__builtin_isfinite(x)` in plain C is accepted by gcc).

Sources: /data/tmp/testtmp/dupwt/repos/cmake/Utilities/cmjsoncpp/src/lib_json/json_value.cpp,
json_writer.cpp.

## Done (2026-12-22)

Fixed by a4537339d7 (__builtin_fpclassify, isnormal, isinf_sign, nan) and
the earlier isinf/isfinite lowering in cparser.inc. Checked on master
68409c26c0: std::isfinite, isinf, fpclassify (zero, NaN, subnormal),
isnormal and signbit, --cxx17, print the same as g++ ("1 0 1 1 1 1 1 1").
