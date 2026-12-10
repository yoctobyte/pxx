---
title: "C++17: `(T (U (a[1])))` tried as a C-style cast and failed hard"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: a parenthesized expression that also reads as a type-id

gcc machmode.h:

```cpp
#define NARROWEST_INT_MODE \
  (scalar_int_mode (scalar_int_mode::from_int (class_narrowest_mode[MODE_INT])))
```

`(T (U (a[i])))` also spells a type-id: a function type taking an array
parameter. The C-style cast branch of `CpParseUnary` parsed it as one and
hit "expected a parameter type" before it could see that no cast operand
follows. Before it tries the type-id, it now finds the matching `)`. If
the token after it cannot begin an operand (and is not `{`, which would be
a compound literal), the parentheses hold an expression.

expr.cc, stor-layout.cc and vr-values.cc get past it.

Test: `test/cpp17/paren_expression_that_reads_as_type_id.cpp` in the
`--cxx17` row.
