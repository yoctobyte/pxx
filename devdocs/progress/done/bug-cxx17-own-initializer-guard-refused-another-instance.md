---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: the own-initializer guard refused a class template static member evaluated for another instance
---

Regression from b286c9d784 (a variable is not usable in its own initializer). CxeInitEnter keyed the stack on the declaration alone, but a static member of a class template's pattern is evaluated under bound arguments: llvm CalculateSmallVectorDefaultInlinedElements<T>::NumElementsThatFit needs sizeof (T), T holds a SmallVector<U>, and U's default N is NumElementsThatFit for U. Refused, the fold failed: on master c718d41ec7 TGLexer, TGParser, TableGen Parser, SmallVectorTest and Path.cpp stopped at `N was not declared` (SmallVector.h:1199) and the test here printed `4 8 8 8 8` for g++'s `4 1 1 72 80` (sizeof (Mid) 8). The stack now holds the bound instance beside the declaration.

Also, from 9904050ea3: CxeName evaluating an unfolded value argument's expression recursed until the compiler's stack overflowed (the same five units, SIGSEGV). It now tries only a closed, non-dependent expression (every name resolved, none a template parameter: CxeArgClosed, CxsNodeDependent), with its nesting limited, and when that does not fold it reads CtAVal as before: some arguments carry their folded value beside the expression, and failing there instead broke llvm unittests/Support/Path.cpp (`N` was not declared, SmallVector.h:1112).

Test: cpp17/default_template_argument_from_a_static_member_evaluated_for_another_instance.
