---
title: "C++17: `struct ::stat` declared a new empty struct, and `::stat(...)` read as a functional cast"
status: done
owner: claude-dupwt
area: cxx17-frontend
created: 2026-12-12
summary: "FIXED 2026-12-13. leveldb's env_posix.cc ('no constructor of stat takes 2 arguments'). Qualified lookup of stat finds the function. CpParseClassSpec walked from a function to the tag it hides only for an unqualified name, so 'struct ::stat file_stat;' declared a second, empty struct stat, and the C stage saw two bodies. CpStartsType took '::stat' (and 'N::name') as a type even when a function of that name hides the tag. Both now apply [basic.lookup.elab] to qualified names too (CpTagHidden). Test test/cpp17/leveldb_partial_spec_declared_first_tag_beside_function_braced_ctor_fit.cpp."
---
