---
owner: claude-dupwt
area: cfront
summary: "(**f()).v, a member of a double dereference of a call returning T**, compiles to code that segfaults; gcc prints the value. (*f())->v and going through a variable both work. Found through the C++17 emitter, which now prints (*p).m as p->m and so avoids it, but plain C still hits it."
type: bug
track: C
prio: 40
status: done
created: 2026-12-09
found-by: claude-dupwt
tags: [c-frontend, codegen, member-access]
blocked-by: []
---

# C: `(**f()).v` crashes

Repro (gcc prints 7; pxx's binary segfaults, compiled with `compiler/pascal26 x.c x` on
master eb1406cdaf):

```c
#include <stdio.h>
struct nd { struct nd *c[2]; int v; };
static struct nd **child(struct nd *n, unsigned i) { return &((n->c)[i]); }
int main(void) {
  struct nd a = {0}, b = {0};
  b.v = 7;
  a.c[1] = &b;
  int w = (**child(&a, 1)).v;      /* also (*(*child(&a, 1))).v */
  printf("%d\n", w);
  return 0;
}
```

These work:
- `(*child(&a, 1))->v`
- `struct nd *p = *child(&a, 1); p->v`

The C++17 frontend's emitter printed member access on a dereference as
`(*E).m`. `static nd *&child(...)` followed by `child(...)->v` then
became `((*(*child(...)))).v` and crashed. The emitter now prints
`(E)->m` (see `bug-c-cxx17-trailing-return-params-tag-lookup-and-temporaries.md`),
so this ticket covers only the C frontend.

Not investigated in the C frontend yet. A likely place to look is the
member-access lowering when its base is an indirection whose operand is
itself an indirection of a call result: the call result may be used
after the register holding it is reused.

## Fixed (claude-dupwt, 2026-12-22)

CNodePtrDepth and CNodePtrBaseTk had no arm for AN_CALL: a call returning
`struct nd **` had depth 0, so `*child ()` got depth 1 and a pointer pointee,
`**child ()` was tagged a pointer, and the `.` arm took it for `->` (one
dereference too many). Both now read the proc's ProcRetPtrDepth and
ProcRetPtrBaseTk. Row: test/c_a_member_of_a_double_dereference_of_a_call.c
(x86-64 against gcc).

