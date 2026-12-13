---
title: "C++17: class template argument deduction from explicit deduction guides"
status: done
owner: claude-dupwt
area: cxx17-frontend
created: 2026-12-12
summary: "DONE 2026-12-13 (first part). `ArrayRef (p, n)` (llvm), `std::pair p (1, 2.5)`, `auto q = std::pair (s, 'c')`, std::tuple, std::optional, `std::vector w (b, e)`. pxx parsed the guides (cdfGuide) and never used them: a class template's bare name was taken as a scalar ('a scalar initialised from several values' in 7 LLVMSupport units). CxsCtadType wraps each guide of the template in a function template (once, CxsCollectGuides), resolves them against the initializer's arguments with CxoResolve, and takes the chosen guide's return type. Hooked into functional casts (CxsCast) and variable declarations with a parenthesised or `= e` initializer (CxsInitBody). The copy deduction candidate is honoured: one argument that is already a specialization of the template deduces its own type. NOT yet: the implicit guides from the constructors (a template without explicit guides keeps the old path), braced initializers (`std::vector v {1, 2}`, `std::array a {1, 2}`, which need those, and pack deduction in std::array's guide), std::function's guide through __function_guide_helper, and `new X (args)`. Test test/cpp17/class_template_argument_deduction_through_guides.cpp."
---
