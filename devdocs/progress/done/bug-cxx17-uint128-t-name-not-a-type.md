---
title: "C++17: gcc's predeclared __uint128_t did not start a declaration"
status: done
owner: claude-dupwt
area: cxx17-frontend
created: 2026-12-12
summary: "FIXED 2026-12-13. googletest 1.15's gtest-printers.h declares 'void PrintTo(__uint128_t v, ::std::ostream* os);'; every leveldb test unit failed with 'expected )'. __uint128_t is now unsigned __int128, and both _t names are in CpStartsType's keyword list. Test test/cpp17/uint128_name_value_pack_arg_and_forwarded_function_ref.cpp."
---
