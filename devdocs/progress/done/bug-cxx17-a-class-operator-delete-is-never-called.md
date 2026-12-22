---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: a delete-expression and the deleting destructor called the global operator delete, never the class's; the all-pxx cc1plus aborted "free(): invalid size" on its first diagnostic
---

# A class's operator delete is never called

Reported by pxx2 (from the website session): the all-pxx cc1plus at
link-s10 aborted with "free(): invalid size" on a missing #include, where
the g++-built one reports the error. Backtrace: free from
pp_token_text::~pp_token_text in pp_token_list::~pp_token_list
(format_phase_2), on the first diagnostic of any kind.

gcc's pp_token and pp_token_list live in an obstack and declare a no-op
`static void operator delete (void *)`. `delete iter` (virtual destructor)
must call it. pxx's deleting destructor (D0) and the non-virtual
delete-expression both called the global _ZdlPv.

Fix: CxsClassOpDelete (sema) finds the class's usual one-parameter
operator delete, in the class or a base. A delete-expression marks it
used. CxgOpDeleteCall (emit) calls it from the delete-expression and from
D0, for an explicit or implicit destructor. Not done: the sized form
`operator delete (void *, size_t)` alone, and array delete
(operator delete[]).

Checked: pretty-print.cc recompiled and relinked into a copy of link-s10
(/data/tmp/testtmp/dupwt/s/cc1fix/link/cc1plus). The missing-#include
case now prints the error and exits 1, an undeclared name gives its
diagnostic, and valid code compiles.

Row: cpp17/a_delete_expression_calls_the_class_operator_delete.
