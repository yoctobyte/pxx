---
title: "C++17: a template argument the evaluator can not fold is silently 0"
status: open
priority: 90
area: cxx17-frontend
created: 2026-12-23
---

`I<f ()>::v` is 0 when f () does not fold, with no diagnostic; g++ takes only a
constant there. It hid the wrong constants of bug-cxx17-constant-evaluation-
lost-writes-through-references, and fmt's endless recursion before that.
PXXDBG=cxe.why lists them. Still unfolded, so still 0:

- a constexpr lambda's call: `auto sw = [] (int &x, int &y) {...}; sw (a, b);`
- a member called on a temporary holding a reference: `C (t).add (6);`

Wanted: an error when the argument is not dependent and no probe is running.
First measure what that rejects (the cpp17 rows, fmt, some gcc files): some
callers may rely on the 0 for arguments they never use.
