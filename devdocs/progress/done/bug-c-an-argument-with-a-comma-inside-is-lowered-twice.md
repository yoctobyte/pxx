---
slug: bug-c-an-argument-with-a-comma-inside-is-lowered-twice
track: C
prio: 70
type: bug
status: done
created: 2026-12-24
owner: claude-dupwt
summary: "f(&g(h(x, (t = 3, t)))->field) called g and h twice"
---

# An argument with a comma somewhere inside is lowered twice

`rd(&id(add(&g, (t = 3, 3)))->h)` ran `add` and `id` twice. The argument path
pins such an argument in a temporary, but only when the lowered value had the
kind the expression has; a field's address is an integer kind in the IR. It
then went on and lowered the whole argument again. Now a lowered value is
always the one that is passed.

Found by the pxx session: the C our C++ front end writes for gtest's EXPECT_EQ
(llvm SupportTests CustomHasher). Test: c_comma_argument_evaluated_once.
