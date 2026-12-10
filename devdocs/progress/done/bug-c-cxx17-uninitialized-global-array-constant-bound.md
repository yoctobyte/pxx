---
title: "C++17: an uninitialized global array with a constant-expression bound was emitted unnamed and unsized"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

gcc tree-streamer.cc defines `unsigned char streamer_mode_table[MAX_MACHINE_MODE];`
and never uses it. The drain analyses only variables that have an
initializer, so the array type kept its unfolded bound. CxbSymbol then failed
on it, and the emitter wrote `unsigned char cxd16_[];`. lto-streamer-out.o and
the other users had `streamer_mode_table` undefined at the cc1 link. The
drain now resolves the type of a namespace-scope variable without an
initializer. Test: cpp17/uninitialized_global_array_constant_bound.
