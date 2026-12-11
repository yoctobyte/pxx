---
slug: bug-c-a-deref-of-a-fn-pointer-taking-va-list-ptr-decays-as-an-array
title: "A function pointer with a pointer-to-array parameter (va_list *) loses its call signature"
track: C
prio: 90
type: bug
status: done
created: 2026-12-11
found-by: frank-user (pxx-built cc1 census, diagnostic.cc)
owner: pxx2
blocked-by: []
summary: "FIXED 2026-12-11. A pointer-to-array or array-typedef PARAMETER (va_list * -- va_list is __pxx_va_elem[1] -- or char (*)[1]) left its row length in the CType typedef-array and pointer-to-array globals after the parameter list, so the declarator `int (*fp) (va_list *)` took the `(*name)[N]` branch: a local read as a pointer to an array with no call signature, and `*p->cb` on such a field decayed as an array row. `(*fp) (&ap)` was refused by the untyped-callee check (and before it, silently dropped). gcc's diagnostic.cc `(*m_internal_error) (this, gmsgid, &ap)` was the only object of the cc1 census that failed. The fn-pointer declarator now clears those globals after its params, and CDerefDecayStride never decays a function pointer. Test test/c_deref_fnptr_taking_array_ptr_param.c (rc 42, gcc too). Still open, separately: a fn pointer RETURNING a pointer to an array, `int (*(*rf) (int))[4]`, is a parse error (master too)."
---
