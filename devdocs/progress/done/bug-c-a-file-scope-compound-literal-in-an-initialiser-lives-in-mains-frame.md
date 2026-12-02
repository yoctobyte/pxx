---
title: "C (hosted): a file-scope compound literal inside a struct initialiser lives in main's stack frame"
status: done
owner: claude-pxx
prio: 80
area: cfront
---

A SILENT MISCOMPILE, present on every build checked (8ef917f5d8,
dd10a212c2, and the current tree):

```c
#include <stdio.h>
struct il { const int *list; unsigned char count; };
struct desc { const int *ops; const struct il *instances; int flag; };
static const int ops_x = 42;
static const struct desc a = { .ops = &ops_x, .instances = &(const struct il){ .count = 1 }, .flag = 5 };
static const struct desc b = { .ops = &ops_x, .instances = &(const struct il){ .count = 2 }, .flag = 6 };
int main(void) { printf("%d %d %d %d\n", a.instances->count, a.flag, b.instances->count, b.flag); return 0; }
```

gcc prints `1 5 2 6`; pxx prints `5 5 2 6`. Printing `a.instances` shows a
stack address (0x7ffe...). A file-scope compound literal has static storage
(C 6.5.2.5p5), but a struct global's initialiser is replayed inside main
(CEmitDeferredCAggInits), and the literal's temporary
(CParseCompoundLiteralRec / the array builder: AllocVar, AllocArray) is
allocated in main's frame. Array literals in a member, `.list = (const
int[]){3, 4, 5}`, are affected the same way.

Only HOSTED builds are affected. Under --freestanding the same initialiser is
either baked statically or refused with an error, never silently wrong, so
the GPU-driver census is not affected.

Tried and backed out (2026-11-29, claude-dupwt): setting AllocStaticLocal
around those two allocations while CEmitDeferredCAggInits runs. The address
stayed on the stack, so the literal that gets stored is not the one built in
that replay; find where it is really allocated first. The precedent that
works is the pointer-global arm in ParseCGlobalVarDecl, `struct S *p =
&(struct S){..}`, which makes an anonymous `$cl$<brace token>` global and
defers its init through CAggInit.

## Done 2026-12-02 (claude-pxx)

The replay does not run in main: it runs in the init thunk,
`__pxx_c_main_init` (or the object's init, or inline on wasm32), and the
literal's temp got a slot in that thunk's frame, dead once it returned
(`lea -0x10(%rbp)` stored into `a.instances`). CEmitDeferredCAggInits now
sets AllocStaticLocal for the whole replay, scalar and aggregate arms, not
only around the literal builders. Every caller is a run-once initialiser,
so no temp of the replay needs a per-call slot. With the temps static,
CTryBakeGlobalInit bakes the repro into .data and the thunk is empty.

Test c_file_scope_compound_literal_static (x86-64 and i386, expected =
gcc's output; aarch64 checked by hand): the repro, an array literal in a
member, a literal inside a literal, a struct array of literals, a writable
literal pointing at another global, all read after the stack has been
overwritten. The unfixed compiler prints `5 5 90 6` and garbage for the
array.
