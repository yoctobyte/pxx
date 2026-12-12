---
slug: bug-cxx17-pragma-pack-is-a-syntax-error
title: "`#pragma pack` in C++ was a syntax error, and packing never reached the layout"
track: C++
prio: 80
type: bug
status: done
created: 2026-12-12
found-by: claude-pxx2
owner: claude-pxx2
blocked-by: []
summary: "FIXED 2026-12-12. cpreproc rewrites `#pragma pack` into a `__PXX_PACK(op,n);` marker that only the C parser understood, and leaves the following line marker on the same line, so the C++ lexer stopped at a mid-line `#` (\"expected a declaration (at `#`)\": 34 of cmake 3.31.9's C++ units, through cmjsoncpp's allocator.h). CxLex now consumes the marker, runs the pack stack in source order and records each change by token index (CxPackAt); a `#` line marker is read anywhere on a line. The ABI bridge caps member alignment with the packing at the class's own token (CxbPackOf), so the parser's backtracking cannot apply a push twice, and a packed union is emitted with its capped alignment. Test test/cpp17/pragma_pack_caps_member_alignment.cpp: pack(1), push 2, pop, pack() reset, union and template instance, sizes, offsets and alignof match g++. Known gap: a template instantiated inside a pack region takes the packing at its own declaration token."
---
