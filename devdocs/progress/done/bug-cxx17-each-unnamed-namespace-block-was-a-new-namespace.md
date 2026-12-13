---
title: "C++17: each `namespace {` block was a new namespace, not the scope's one unnamed namespace"
status: done
owner: claude-dupwt
area: cxx17-frontend
created: 2026-12-12
summary: "FIXED 2026-12-13. The namespace parser looked up an existing namespace only by name, so every unnamed block made a fresh namespace. A class forward-declared in one block and defined in the next became two classes, and functions whose types named it became separate overloads: llvm Timer.cpp's `static Name2PairMap &namedGroupedTimers();` and its definition made the call ambiguous. An unnamed block now reopens the enclosing scope's unnamed namespace ([namespace.unnamed]). Test test/cpp17/unnamed_namespace_blocks_reopen_one_namespace.cpp."
---
