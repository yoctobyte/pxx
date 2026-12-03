---
slug: bug-c-an-alias-in-an-executable-becomes-a-dynamic-import
track: C
prio: 55
type: bug
status: done
owner: claude-dupwt
closed: 2026-12-03
created: 2026-11-26
found-by: pxx2 (while testing bug-c-the-alias-attribute-was-ignored)
tags: [cfront, symbols, silent, elfwriter]
blocked-by: []
summary: "In a whole-program build (no --emit-obj), an alias -- file-scope `__asm(\".globl add\\nadd = impl_add\")` or `__attribute__((alias(\"impl_add\")))` -- is not emitted: a call to `add` becomes a dynamic import and the program dies at start with `symbol lookup error: undefined symbol: add`. The object path (writeELFRelX64General) handles both. The executable writer should bind the alias name to the target's body (or refuse at compile time); today it fails only at run time."
---

# An alias in an executable becomes a dynamic import

```c
int impl_add(int a, int b) { return a + b; }
__asm(".globl add\nadd = impl_add");          /* or: */
/* int add(int, int) __attribute__((alias("impl_add"))); */
int add(int, int);
int main(void) { return add(2, 3) - 5; }
```

`pascal26 x.c x` compiles and links; `./x` prints
`symbol lookup error: ./x: undefined symbol: add`.

The aliases are recorded (CFsaAlias*) and consumed only by the object writer
(elfwriter.inc, ObjPlanFsaAliases). The executable path resolves a call to
an undefined-here name as an import.

Fix direction: in the executable path, resolve a call/address of an alias
name to the target's proc or symbol (the alias is the same address), before
import binding. At least refuse at compile time, naming the alias, rather
than leave a run-time failure.

Not urgent for Nodisx (every recipe builds with --emit-obj); left because
elfwriter.inc was another session's area that day.

## Fixed 2026-12-03 (claude-dupwt)

The front end now resolves the alias. CExeAliasTarget (cparser.inc) maps an
identifier that is a recorded alias (CFsaAlias*: the lexer's alias
attributes plus file-scope asm `a = t`) to its target, following chains, in
ParseCPrimary's identifier arm. It applies only in an executable (not
--emit-obj or --shared, where the object writer already emits the alias
symbol), and only when no local or parameter of that name shadows it.
Calls, function pointers and data aliases all bind to the target's address.
An alias declared after its use works too, because the body pass already
sees every alias.

Row c_alexe26 (test/c_alias_in_an_executable.c) covers attribute, weak and
asm aliases, a data alias, a static target, a shadowing parameter and an
alias declared after its use. It prints `5 20 9 4 9 2 42` like gcc. The
c8c7c8cf75 compiler refuses it (`undefined reference to extern variable
g_al`).
