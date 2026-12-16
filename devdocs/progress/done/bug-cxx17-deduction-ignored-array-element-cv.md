---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: deducing const T from an array argument read the array's own cv (always none) instead of its element's
---

pxx keeps an array type's cv on its innermost element ([basic.type.qualifier]/3), so P = const T against A = const int[3] failed, and const T (&)[N] had no viable function for a 2-D array: std::size(Inputs) of a const char *[][3] (llvm unittests/Support/CommandLineTest.cpp). const T & from const int[4][5] also deduced T = const int[4][5]. CxtDeduceType's template-parameter case now reads the element cv (CxtElemCv) and drops P's cv from the element (CxtDropCv); CxtDeduceArg's reference case does the same at any rank.

Test: cpp17/template_deduction_reads_an_array_arguments_cv_from_its_elements.
