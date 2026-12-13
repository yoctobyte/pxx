---
title: "C++17: a pointer to a function returning a non-trivial class was lowered as a plain struct return"
status: done
owner: claude-dupwt
area: cxx17-frontend
created: 2026-12-12
summary: "FIXED 2026-12-13. The functions themselves return such a class through a hidden first pointer (cxret) and take by-value classes by invisible reference. CxgDeclarator's ctkFunc case lowered a function type with the C struct return and by-value params, so a call through 'G (*)()' read a struct the function never made. googletest's ParameterizedTestSuiteInfo::RegisterTests calls the INSTANTIATE generator that way, so leveldb_tests (pxx objects) crashed in a shared_ptr copy before its first test. Function types now lower as the signatures do; CxgCallExpr passes the slot on pointer calls; CxgIsSretCall (via a new CxgCallFnType) sees them too, so the result is built in place. A bitwise copy out of a scratch slot left std::string's short-buffer pointer aiming at the slot ('free(): invalid size'). Test test/cpp17/function_pointer_to_class_by_value_return_and_param.cpp."
---
