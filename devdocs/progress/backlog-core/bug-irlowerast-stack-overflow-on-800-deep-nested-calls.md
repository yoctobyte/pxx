---
slug: bug-irlowerast-stack-overflow-on-800-deep-nested-calls
track: core
prio: 50
type: bug
status: backlog
created: 2026-12-31
owner: unassigned
summary: "the pxx-built compiler overflows its 8 MB stack in IRLowerAST at ~800 nested calls (C or C++); the FPC-built one takes 1200; clang Driver MSP430.cpp crashes"
---

# IRLowerAST overflows the stack on ~800 nested calls

    int f(int x, int y) { return x + y; }
    int g(void) { return f(f(f( ... f(0, 1) ..., 1), 1), 1); }   /* n deep */

With `ulimit -s` 8192, pascal26 (self-built, dd60c04858 and claude/tempeh2)
compiles n = 600 and segfaults at n = 800, 1000, 1200. The FPC-built
compiler of the same source compiles all of them. A C++ chain of member
calls (`s.c(1).c(1)...`, 1500) crashes the same way.

The fault is a stack overflow (gdb: the write below the stack limit) at
the entry of IRLowerAST, whose frame is $15C0 (5568) bytes in the pxx
build (symbol from `--map` of a byte-identical self-build), so roughly
10 KB of stack per nesting level.

Seen in the wild: clang/lib/Driver/ToolChains/MSP430.cpp,
`llvm::StringSwitch<bool>(MCU)` followed by ~650 `.Case (NAME, true)` from
MSP430Target.def: rc=0 in the 28 Dec census, SIGSEGV now (RC binary too),
so it sits at the edge and frame growth since then pushed it over.

Fix options: shrink IRLowerAST's frame (move the big cases' locals into
helpers), or make the compiler run on a larger stack (a thread with its
own stack, or setrlimit and re-exec), as gcc does not need either for
this depth. Repro files: /data/tmp/pxx-sdred/t/d600.c ... d1200.c.
