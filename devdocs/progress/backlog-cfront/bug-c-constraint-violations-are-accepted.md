---
prio: 40
type: bug
status: backlog
---

# C: constraint violations that gcc refuses compile without a message

Found 2026-12-29 with one-line programs. Each of these compiles:

- const: `*cp = 4;`, `s.c = 4;`, a local or an array of pointers;
- switch: a struct as the controlling expression;
- operators: `p * 2`, `p + p`, `-p`, `p < 1.5`, `y[p]`, `~1.5`, `1.5 % 2`,
  `1.5 << 2`, `s++` of a struct, `*x` of an int, `&` of a register variable;
- members: `p->a` where p is an `int *`, `s->a` where s is not a pointer;
- arrays as lvalues: `y = p`, `y++`;
- declarations: a second `int x2;` in one block, a second enumerator A, a second
  parameter a, `void v;`, `int arr[];` in a block, `typedef int T = 3;`,
  `extern int ex = 5;` in a block, `unsigned float`, `long char`,
  `static extern int`;
- scope: `for (int i = 0; ...) { } i = 3;` still sees i;
- `void *vp; vp = *vp;`

Done the same day (batch 235): the number of arguments, stores to file-scope
const objects, duplicate `case` and `default` labels.

A check added here meets old code: compare the refusals over busybox, SQLite,
Lua, zlib and a Linux build before and after. `T f()` takes any arguments (before
C23), and so does a K&R definition, which CRewriteKnRDefs turns into a
prototype.
