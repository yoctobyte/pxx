---
slug: bug-irlowerast-stack-overflow-on-800-deep-nested-calls
track: A
prio: 40
type: bug
status: done
created: 2026-12-31
summary: The self-built compiler crashed at some 800 nested calls; it now raises its own stack limit to 64 MiB at startup.
---
The parsers and IRLowerAST recurse once per nested expression, about 10 KB a
level in a pxx-built compiler, so the default 8 MiB stack ended between 600
and 800 levels (clang's MSP430.cpp chains 650 `.Case` calls).

RaiseStackLimit (util.inc) raises the soft RLIMIT_STACK to 64 MiB, or to the
hard limit when that is lower, and leaves a higher limit alone. Linux applies
it to the running main stack. 5000 levels compile in C, C++ and Pascal.

Not covered: Windows (fixed by the image header), and a compiler run under
qemu-user, which fixes the guest stack at start (use `ulimit -s` outside).
IRLowerAST's own frame is still 5.5 KB; splitting it is a separate job.
