---
title: "C++17: `-include cstdint` was forced into the C++ runtime's C as well, and its `namespace std` stopped the C parser"
status: done
owner: claude-dupwt
area: cxx17-frontend
created: 2026-12-12
summary: "FIXED 2026-12-12; ninja's googletest builds with `-include cstdint`. CxgEhAddRuntime preprocesses lib/cxxrt (and the va_list prelude) with CPreprocess, which runs every command-line -include first. So the C++ header went into C: 'stray token at top level: namespace' in c++config.h. The translation unit already has the forced includes, so CCmdIncludeCount is now 0 while the runtime is preprocessed. The runtime no longer sees tools/cxx/gxx15-cxx17-predefs.h either; it is freestanding C and needs none of it. Test test/cpp17/forced_include_of_a_cxx_header.cpp, as its own Makefile block, because it needs the extra flag."
---
