---
title: "C++17: a class temporary bound to a local reference was destroyed at the end of its declaration"
status: done
owner: claude-dupwt
area: cxx17-frontend
created: 2026-12-12
summary: "FIXED 2026-12-13. `const std::string &str = ss->str ();` (googletest's StringStreamToString, and so every StreamableToString): the temporary was an ordinary full-expression temporary, destroyed at the `;`, and the reference read freed memory. leveldb_tests (pxx objects) ignored every --gtest_* flag longer than the short-string buffer. CxgVarDecl's reference arm now gives a class prvalue that needs a destructor (bound directly, or to a base of it) a hidden local of its own (CxgRefLocalExtends, a synthetic declaration `<name>_lx`), built in place by CxgInitInto and destroyed with the block, EH-registered. Shapes CxgInitInto cannot build in place keep the old path. Not covered: lifetime extension through a member of a temporary or a braced aggregate's reference member. Test test/cpp17/reference_bound_temporary_lives_with_the_reference.cpp."
---
