---
title: "C++17: a braced argument was taken to fit any class, so set<pair<int,int>>::insert({1, 2}) was ambiguous"
status: done
owner: claude-dupwt
area: cxx17-frontend
created: 2026-12-12
summary: "FIXED 2026-12-13. CxoListIcs0 gave a braced list to a class parameter a user-defined conversion without looking at the class. So insert(node_type&&) competed with insert(value_type&&) for {1, 2}, and map/set inserts of braced pairs were ambiguous. CxoListFitsCtor now refuses a list that none of the class's own constructors can take: the element count must fit the parameters with defaults, and every non-list element must convert. It stays lenient for constructor templates (also an instance's member templates), initializer_list constructors, inherited constructors, and classes without constructors (aggregates, instances not made yet). Test test/cpp17/leveldb_partial_spec_declared_first_tag_beside_function_braced_ctor_fit.cpp."
---
