---
title: "C++17: a pack expanded through a value template argument was refused (node kind 67)"
status: done
owner: claude-dupwt
area: cxx17-frontend
created: 2026-12-12
summary: "FIXED 2026-12-13. std::thread's _Invoker::_M_invoke is 'std::__invoke(std::get<_Ind>(std::move(_M_t))...)'. CxiNodePackLen looked at a name's TYPE template arguments for the pack only, so the expansion had no length and leveldb's env_posix.cc failed with 'not supported (node kind 67)'. Value arguments are now walked too. Test test/cpp17/uint128_name_value_pack_arg_and_forwarded_function_ref.cpp."
---
