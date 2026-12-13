---
title: "C++17: a braced local array's element temporaries got destructors for a second, never-built set"
status: done
owner: claude-dupwt
area: cxx17-frontend
created: 2026-12-12
summary: "FIXED 2026-12-13. ninja's GraphTest.EdgeQueuePriority aborted with free(): invalid size at `Edge *edges[3] = { GetNode(\"out1\")->in_edge(), ... }`. For a braced local, CxgDecl ran CxgExpr on the initializer twice: the first result became the C, and the second was used only to find the opening brace. Each run made the elements' std::string temporaries and queued their destructors. The second set (t6..t11) was never constructed but was destroyed. The initializer is now emitted once; the brace is in the compound literal's type prefix, which has no temporaries. Test test/cpp17/braced_local_array_element_temporaries_destroyed_once.cpp (master pxx62 segfaults on it)."
---
