---
title: "C++17: `Entries::value_type (k, v)` through a typedef of a specialization's member was \"not a value\""
status: done
owner: claude-dupwt
area: cxx17-frontend
created: 2026-12-12
summary: "FIXED 2026-12-12. ninja's build_log.cc has typedef ExternalStringHashMap<LogEntry *>::Type Entries and calls entries_.insert (Entries::value_type (k, v)). The qualifier is dependent-looking (a typedef of a member of a concrete specialization), so the parser cannot tell `value_type` is a type. It makes a call, and sema failed with \"`value_type` is not a value\". CxsCall now asks the qualifier's instance: if the member is a type, the call becomes a functional cast, handled by CxsCast directly (the node is already marked done, so CxsExpr would skip it). Test test/cpp17/functional_cast_through_a_member_typedef_of_a_specialization.cpp."
---
