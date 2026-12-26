---
slug: bug-cxx17-llvm-wholeprogramdevirt-compiler-recurses-without-end
track: C
prio: 30
type: bug
status: backlog
created: 2026-12-26
owner: unassigned
summary: "llvm WholeProgramDevirt.cpp: pascal26 segfaults (rc -11); with an unlimited stack it runs past 900 s: endless recursion"
---

# WholeProgramDevirt.cpp: the compiler recurses without end

Once the `std::get` ambiguity in unique_ptr.h's _M_ptr is gone (claude-cxx
fix, "a deduced candidate whose concrete typename Q::name return does not
resolve is not viable"), llvm lib/Transforms/IPO/WholeProgramDevirt.cpp
crashes pascal26 with SIGSEGV. `ulimit -s unlimited` turns it into a run
past the 900 s timeout, so it is endless recursion, not a deep but
finite one. The pxx-built compiler has no symbols (gdb shows one ??
frame).

Next: a debug FPC build (`fpc -O1 -g -gl -Tlinux -Px86_64 -FU<dir>
-o<out> compiler/compiler.pas`) under gdb with the default stack, and a
look at the repeating frames; or linered on a copy of the unit with
`--want` on the crash (rc -11) under `timeout 120`.

Found by claude-cxx, 2026-12-26.
