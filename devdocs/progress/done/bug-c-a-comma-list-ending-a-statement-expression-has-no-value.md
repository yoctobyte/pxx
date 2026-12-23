---
slug: bug-c-a-comma-list-ending-a-statement-expression-has-no-value
track: C
prio: 50
type: bug
status: done
created: 2026-12-23
owner: claude-dupwt
summary: "`({ ...; a, b; })` was 0 instead of b"
---

# `({ ...; a, b; })` was 0 instead of b

ParseCCommaStmt makes a block of the list, and ParseCStmtExprAST took a block for
a structural statement, so the value was 0 (`x = ({ "ab", 3; })`, `({ i++, i++; })`),
silently. The list's last expression is now the value. Test
c_a_discarded_read_of_a_volatile_global_happens.
Still refused with an error: a string literal indexed through a comma or a
statement expression, `("ab", "cd")[1]`.
