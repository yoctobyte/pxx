---
title: "C++17: `K (f ()).m ()` was read as a declaration of a function f"
status: done
owner: claude-dupwt
area: cxx17-frontend
created: 2026-12-12
summary: "FIXED 2026-12-13. leveldb's dbformat_test.cc: 'InternalKeyComparator(BytewiseComparator()).FindShortestSeparator(&result, l);' failed with 'expected ; (at .)'. CpStmtIsDecl took 'T (f ())' as the declaration of f. No declarator's parentheses are followed by . or ->, so the statement is now an expression when they are. Test test/cpp17/global_qualified_dependent_value_and_functional_cast_member_call.cpp."
---
