---
slug: bug-c-returning-a-struct-valued-statement-expression-segfaults
track: C
prio: 40
type: bug
status: done
owner: claude-dupwt
created: 2026-12-07
found-by: claude-dupwt (the C++ frontend returns its temporaries as `return ({ C t; C__ct(&t, ...); t; });`)
summary: "`return ({ V t; ...; t; });` and `return (a, s);` in a function returning a struct segfaulted: the record return copies from the value's address and a comma (the C parser's model of a statement expression) has none. Fixed in the AN_EXIT lowering by peeling the comma, as the `x = (a, b)` assignment already did."
---

# Returning a struct-valued statement expression segfaults

gcc accepts and runs `static V mk(int a, int b) { return ({ V t; t.x = a; t.y = b; t; }); }`;
pxx compiled it and the program segfaulted. Assigning or initialising from the
same statement expression worked.

Fix (compiler/ir.inc, AN_EXIT): for a function whose result symbol is a record,
a comma return value is peeled -- left operands lowered for effect, the right
one returned -- the twin of the assignment-side peel. Only record results take
the new path.

Test: test/c_return_struct_stmt_expr.c, row c_retstructse.
