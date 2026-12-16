---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: a generic lambda in a function template instance captured a local twice, once as the pattern's local
---

The generic operator()'s body looks names up from the pattern, so it found the function template pattern's parameter (S2 const &) where the capture (explicit, or [&]/[=] by prescan) named the instance's; CxlFind missed and a second field was added, the dependent one laid out as an int. llvm SetOperations' set_intersect ([&S2](const auto &E)) failed in C with an assignment between a struct and a scalar. CxlFindLocal matches the instance local to its pattern by name and declaration token, retargeting a capture made for the pattern's.

Test: cpp17/generic_lambda_in_a_function_template_captures_each_variable_once.
