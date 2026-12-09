---
title: "C++17: a function template's own name with template arguments inside its body parsed as comparisons"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: `f<T> (x)` inside f's own body

While a function template's body is being parsed, its name finds its
pattern, a function in the template scope. The template declaration is made
only after the body, so `CpDeclIsTemplate` said no, and `f<T>(n - 1)` was
read as `(f < T) > (n - 1)`. The `T` operand then failed in sema with "node
kind 76 not supported". It also hit a second overload of an earlier
template: gcc machmode.h's `dyn_cast <T> (m.else_void ())` inside `dyn_cast
(const opt_mode<U> &)` (coverage.cc, optabs-query.cc and every unit
reaching that inline).

The expression parser now takes a function pattern in a template scope that
has no template yet as a template name.

Test: `test/cpp17/function_template_names_itself_in_body.cpp` in the
`--cxx17` row.
