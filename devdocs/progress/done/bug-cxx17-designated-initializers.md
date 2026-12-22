---
title: "C++17: designated initializers are not parsed"
status: done
priority: 80
area: cxx17-frontend
created: 2026-12-23
---

`{ .multi = output_1 }` stopped with "expected an expression (at `.`)": gcc
15's generated insn-output.cc. The names are kept on the list node (CtNOp) and
CxsDesignate makes it a plain list once the class is known; a union's member
is CxsUnionPick. Order must be declaration order, as g++ requires.

Beside it: with --cxx17 a `.c` file is C++, as with g++ (gcc builds libgcc's
libgcov-util.c so). Row cpp17/designated_initializers.
