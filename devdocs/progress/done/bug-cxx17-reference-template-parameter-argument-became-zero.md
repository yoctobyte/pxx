---
title: "C++17: a reference non-type template parameter's argument became the value 0"
status: done
owner: claude-dupwt
area: cxx17-frontend
created: 2026-12-12
summary: "FIXED 2026-12-13. CxeArgEntity (CxtArgEntity) took a variable as a template argument's entity only when written &var. A reference parameter's argument is the variable named bare (`template <const fltSemantics &S>` given semIEEEdouble, llvm APFloat.cpp:3636). The argument stayed an IntLit 0, so S.minExponent was member access on a ref (sema), and C held `(0).minExponent` once that was patched. Every instance was the same one too. A bare variable that cannot be a value (a class object, or a variable neither const nor constexpr, not an array) is now the entity. CxiNode's substitution names a variable argument plainly, without &, when the parameter is a reference. APFloat.cpp compiles. Test test/cpp17/reference_template_parameter_names_its_object.cpp."
---
