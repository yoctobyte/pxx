---
title: "C++17: `obj.f<T>()` read as a comparison when the enclosing scope has a non-template f"
status: done
owner: claude-dupwt
area: cxx17-frontend
created: 2026-12-12
summary: "FIXED 2026-12-13. llvm's Error.h, inside class ErrorList (derived from ErrorInfoBase, which has a non-template virtual isA): `E1.isA<ErrorList>()` calls Error's member template. CpParseIdExpr decided whether `<` opens template arguments by looking the name up in the enclosing scope. It found the inherited non-template isA, took the shape guess only when nothing was found, and parsed `E1.isA < ErrorList > ()`: 'expected an expression' at Error.h:414 in ~55 of LLVMSupport's units. A name after `.` or `->` is looked up in the object's class ([basic.lookup.classref]), which only sema knows. An unqualified member name now takes the shape test (CpLooksLikeTArgs) whatever the enclosing scope calls it, and `obj.template f<T>` is a template-id outright. LLVMSupport census 72 -> 92 of 155 C++ units. Test test/cpp17/member_template_call_beside_an_inherited_non_template_name.cpp."
---
