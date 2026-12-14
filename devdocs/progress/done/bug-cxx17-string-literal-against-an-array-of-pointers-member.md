---
title: "C++17: a string literal against an array-of-pointers member took the whole array"
status: done
owner: claude-dupwt
created: 2026-12-12
area: cxx17-frontend
summary: "CxsInitListTo and CxsElide treated a string literal against any array member as initializing that array itself ([dcl.init.string] is for character arrays only). So std::array<const char *, 3>{\"[]\", \"<>\", \"()\"} put \"[]\" against all of _M_elems, and the rest were 'too many initializers' (llvm FormatProviders.h:377). Pre-existing: 74f5d584a0's YAMLTraits fix only made llvm BalancedPartitioning.cpp reach it, which pxx2's census saw as a regression. Both places now ask CxsIsCharArray."
---

Test: test/cpp17/string_literals_initialize_an_array_of_pointers_member_one_each.cpp
(g++ `y p 197` and `abc 4 uv mn xyz ab cd`; frozen latest-74f5d584a0 gives
"too many initializers"). It covers char-array members, nested char arrays
and an explicit inner brace too.
