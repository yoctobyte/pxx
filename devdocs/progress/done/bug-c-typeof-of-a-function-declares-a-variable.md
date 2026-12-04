---
slug: bug-c-typeof-of-a-function-declares-a-variable
track: C
prio: 45
type: bug
status: done
owner: claude-dupwt
closed: 2026-12-04
created: 2026-11-26
found-by: pxx2 (while testing bug-c-the-alias-attribute-was-ignored)
tags: [cfront, declarations, typeof]
blocked-by: []
summary: "`extern __typeof(f) g;` where f is a FUNCTION declares g as a variable, not a function. A call `g(...)` then fails at link with `undefined reference to extern variable 'g'` (an executable), or would call through the bytes at g (an object). gcc declares a function of f's type. libbsd's and glibc's alias idioms use it (`extern __typeof(impl) name __attribute__((alias(...)))`); it works today only when a prototype of g came first, as in dhcpcd."
---

# `__typeof` of a function declares a variable

```c
static int impl(int n, ...) { return n; }
extern __typeof(impl) g __attribute__((alias("impl")));
int main(void) { return g(0); }
```

pxx: `undefined reference to extern variable 'g'`. gcc: g is a function
`int (int, ...)`.

Fix direction: CExpandFnTypedefDecl already rewrites a declaration through a
FUNCTION TYPEDEF into an ordinary prototype in pass 1. `__typeof(f)` /
`typeof(f)` naming a function is the same shape; it needs f's parameter
tokens (the prototype or definition seen earlier) and can reuse that rewrite.

## Fixed (2026-12-04, claude-dupwt)

A pass-1 token rewrite, CRewriteTypeofOfFunction in compiler/cparser.inc, runs
beside CRewriteKnRDefs and CRewriteBracedCharStrInit. `typeof ( f )`, in any
spelling (`typeof`, `__typeof`, `__typeof__`), where f is a file-scope function
declaration or definition, becomes `__pxx_typeof_fn_f`. A
`typedef <return type> __pxx_typeof_fn_f (params);` is inserted once after f's
first declaration, with storage classes and attributes dropped. The existing
function-typedef path then does the rest, so `extern __typeof(impl) g` is a
prototype, `typeof(sq) sq2;` declares a function, and `typeof(f) *fp` is a
function pointer. A local variable that shadows a function name keeps its
object type.

Test: row c_tyfn26, test/c_typeof_of_a_function.c (alias idiom, prototype
through typeof, pointer, cast, sizeof, header function, shadowing local);
the output matches gcc.
