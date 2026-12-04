---
title: "C: an unbraced if/else/while/do/for body that is a cast or binop around a call never ran"
status: done
owner: claude-dupwt
prio: 80
area: cfront
created: 2026-12-04
found-by: claude-dupwt (crtl's setuid broadcast lost `if (rc != 0) __sync_fetch_and_sub(&pending, 1);` on Rainyday)
---

`if (c) (int)f();`, `if (c) f() + 1;`, `while (..) (int)f();`, `do (int)f();
while (..);` and, the way it was found, `if (c) __sync_fetch_and_sub(&p, 1);`
(an atomic builtin is its helper call under a cast to the pointee type): the
body was lowered as a bare value nobody uses and pruned. The call never
ran. Braces hid it: a block's statements are AN_BLOCK(AN_SEQ ...), which
lowers each as a statement. A bare call was fine; a cast or binop around one
was not. Every target, every -O level; the old compiler too.

Fix (cparser.inc, CArmStmt): the body of if/else, while, do and for, when it
is not already a statement kind, goes into a one-statement AN_BLOCK, the
shape braces make. A bare AN_SEQ is not enough, which was tried first. Not
done in ParseCStatementAST: a GNU statement expression reads its value from
its last statement's kind.

The IR-level cause (an arm that is a non-call value is dropped) is left
alone: only the C frontend produces such an arm.

Test: row c_ubody26 (test/c_unbraced_body_wrapped_call_runs.c) vs gcc at
-O0/-O2, i386, aarch64: twelve body shapes, two statement expressions and
five atomic builtins.
