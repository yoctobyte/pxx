---
title: "C++17: __builtin_memchr and the other pointer-returning builtins were typed int, so std::find on char pointers cut its result to 32 bits"
status: done
owner: claude-dupwt
area: cxx17-frontend
created: 2026-12-12
summary: "FIXED 2026-12-13. ninja's StringPieceUtilTest.SplitStringPiece segfaulted in memchr's caller. libstdc++ 15's std::find on char pointers does `auto __p1 = __builtin_memchr(...)`, and C++ sema gave every builtin it did not know the type int. The match's address was truncated, so std::find returned garbage (wrong offsets in a plain test, a crash in ninja). Sema now types the pointer-returning builtins: memchr, memcpy, memmove, memset, mempcpy, alloca, malloc, return/frame_address, assume_aligned (void*); strchr, strrchr, strstr, strcpy, strncpy, strcat, stpcpy, strpbrk (char*). It also types bswap16/32/64, object_size, and the huge_val/inf/nan/fabs families. Not fixed: the C stage has no __builtin_huge_val. Test test/cpp17/pointer_returning_builtins_keep_their_type.cpp."
---
