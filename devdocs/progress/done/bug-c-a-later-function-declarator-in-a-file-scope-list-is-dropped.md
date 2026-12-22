---
summary: "C: `int *f(..), *g(..);` at file scope never declared g; Rainyday main (f7bad35, net.h) stopped building with pxx"
type: bug
prio: 90
---

# C: a later function declarator in a file-scope list is dropped

- **Type:** bug (C frontend). Reported 2026-11-29 by a Nodisx session: Rainyday main
  can no longer be built by pxx. Since Rainyday f7bad35,
  kernel/net/net.h:109 declares
  `int *lo_up_of(struct ns *n), *lo_addr_of(struct ns *n);`, and netlink.c
  failed with "call to undeclared function: lo_addr_of". Rainyday was pinned
  at c2e511f meanwhile.
- **Status:** done

## Symptom

At file scope, every one of these failed with "call to undeclared function:
g", where gcc accepts them:

```c
int *f(int), *g(int);
int *f(int), g(int);
int a, g(int);
int *a, *g(int);
int a = 5, g(int), arr[3] = { 1, 2, 3 };   /* "stray token: arr" */
```

Only `int f(int), g(int);` and `int f(int), *g(int);` worked.

## Cause

CSplitDeclarators rewrites a list into one declaration per declarator, but
for a plain declaration it fired only when the first declarator was a bare
`name(`. That test read Tokens[ds] after the stars had been walked back onto
it, so a pointer-returning first prototype failed. A function after a
variable was not split at all, and ParseCGlobalVarDecl does not declare one.
Separately, the scan stopped at any depth-0 `{`, so a list with a braced
initialiser was never split.

## Fix

- The split fires when ANY declarator in the list is a function declarator:
  a name at depth 0, outside an initialiser, followed by `(`. Attribute,
  asm and typeof keywords are excluded.
- A depth-0 `{` after a depth-0 `=` is a braced initialiser, walked as a
  group, not a function body.

Checked on the real source: pxx without the fix fails Rainyday's
kernel/net/netlink.c with the reported error, and with it the file compiles.
The test used a stand-in config.h.

Test c_file_scope_list_later_function_declarator (row c_fsfd26), against
gcc on x86-64 and i386. It covers pointer-returning prototypes, functions
after initialised variables and arrays, static and extern lists, a
`const char *` list and a braced initialiser.
