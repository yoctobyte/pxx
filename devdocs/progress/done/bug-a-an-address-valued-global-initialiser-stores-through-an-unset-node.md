---
track: A
prio: 95
type: bug
---

# A global initialised with an address stores through an unset node

`int *p = &g;` at file scope: "IR_UNSUPPORTED: frontend could not lower AST node
(kind 0)". Every C program that includes `<stdio.h>` had one, so C was broken on
master from efc737ea6f (pushed with 82c0988e70) until this commit.

**Cause:** efc737ea6f moved the building of an initialiser's target into
`InitTarget`. The `PI_ELEM_ADDRG` arm of `CompilePendingGlobalInits` still set
`target := identNode`, a variable nothing assigned any more.

**Fix:** the arm keeps the target `InitTarget` built (the plain symbol for that
marker), and the variable is gone.

**Tests:** the existing C rows show it (154 of 154 failed on seven). The
pre-landing check had no C program in it; it runs a sample of the C rows now.
