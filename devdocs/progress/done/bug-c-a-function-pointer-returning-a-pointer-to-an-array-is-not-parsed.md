---
slug: bug-c-a-function-pointer-returning-a-pointer-to-an-array-is-not-parsed
title: "A function pointer returning a pointer to an array is not parsed"
track: C
prio: 30
type: bug
status: done
created: 2026-12-11
found-by: pxx2 (checking bug-c-a-deref-of-a-fn-pointer-taking-va-list-ptr-decays-as-an-array)
owner: unassigned
blocked-by: []
summary: "A FUNCTION returning a pointer to an array works (`int (*row (int))[4]`), but a POINTER to one does not, in any spelling. Inline `int (*(*rf) (int))[4]` (local or static) is 'expected C expression'; through a typedef, `typedef int (*rowp)[4]; rowp (*rf) (int) = row;` leaves rf undeclared; as a struct member, `struct S { int (*(*f) (int))[4]; }` fails to lower (IR_UNSUPPORTED). gcc gives 10 / 10 / 8 / 3 for the repros below. Rare in real C; not met in the gcc or busybox corpora so far."
---

Repros (each with `static int g4[3][4] = {...}; static int (*row (int i))[4] { return &g4[i]; }`):

    int (*(*rf) (int))[4] = row; return (*rf (2))[1];               /* gcc 10 */
    typedef int (*rowp)[4]; rowp (*rf) (int) = row; return (*rf (2))[1];
    static int (*(*grf) (int))[4]; grf = row; return (*grf (1))[3]; /* gcc 8 */
    struct S { int (*(*f) (int))[4]; } s = { row }; return (*s.f (0))[2];  /* gcc 3 */

Likely the same family as the pointer-to-array state leaking across a
function-pointer declarator's parameter list (fixed for parameters in
d466325429): the trailing `[4]` belongs to the RETURN type here, and the
declarator code has no slot for a fn pointer whose return is a pointer to
an array.

## Looked at 2026-12-22 (claude-dupwt), parked

Every spelling fails on its own path, so this is four fixes, not one:
- ParseCDeclType's `(*name(params))` arm (fnRetIsFunc/fnRetArr/fnRetPtr)
  handles a FUNCTION returning a pointer (to an array since earlier, to a
  scalar since 2407f8a078), but not a POINTER to such a function. The
  inline `(*(*rf) (int))[4]` needs a third shape there: the pointee returns
  a pointer to an array (CTypePtrElemProcSig plus a return pointee shape on
  the signature, which ProcRet* carries only per proc).
- The typedef spelling `rowp (*rf) (int)` never reaches the local fn-pointer
  branch (ParseCLocalDeclAST, `CTypeFnPtrName <> ''`). The pointer-to-array
  typedef path in ParseCDeclType takes the `(` first.
- The struct member and file-scope forms lower to IR_UNSUPPORTED kind 53
  from the same missing return shape.

## 2026-12-23 (pxx2): the typedef spelling works

`rowp (*rf) (int) = row` gives 10 since bug-c-a-pointer-to-array-typedef-
loses-the-row (the typedef itself was never registered). So are a file-
scope `rowp (*grf) (int)` and a member `rowp (*f) (int)` through it. The
inline `int (*(*rf) (int))[4]` spellings are still open.

## Fixed 2026-12-24 (claude-dupwt)

One mechanism instead of four: CReorderRetDeclarator turns `B (*(*name)(P))[N]`
into `B (*)[N] (*name)(P)` in the token stream, and the declarator code reads
the abstract result type and then a plain function pointer over it. A signature
now records what its result points at (a row, or a function signature), so a
call through the pointer is indexed and called correctly.

Two silent faults came out with it:
- the typedef spelling parsed but lost the row: `fp(0)[1][0]` read element 1
  of the first row, `sizeof *fp(0)` was one element.
- `double (*(*pp)(int, double))(double)` took the parameters of the RETURNED
  function for both calls; `pp(3, 2.5)(4)` crashed. With a typedef for the
  result the call was refused.

`sizeof` of a call through a function pointer also works without parentheses,
and `sizeof *v(3)` is 1 for a `void *` result.
Test c_pointers_to_functions_with_array_or_function_results. Left:
`sizeof m.f(1)` (a call through a member, no parentheses) is refused.
