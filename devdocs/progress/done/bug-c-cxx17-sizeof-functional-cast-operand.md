---
title: "C++17: sizeof (T (expr)) is a functional cast, not a function type"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

sizeof/alignof ( ... ) took any operand starting with a type as a type-id,
so `sizeof (bool (!w.empty ()))` (libcody's Assert macro) failed with
"expected a parameter type". CpFunctionalCastAhead: a type of names and
`::` followed by `(` and a token that cannot begin a parameter declaration
(not a type, `)`, `*`, `&`, `&&`, `...`, `[`) is a functional cast, so the
operand is an expression. Reported by pxx (cc1plus lane, libcody).
Test: cpp17/sizeof_functional_cast_operand.
