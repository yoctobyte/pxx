---
title: "C++17: a braced list of strings was taken as convertible to std::string"
status: done
owner: claude-dupwt
area: cxx17-frontend
created: 2026-12-12
summary: "FIXED 2026-12-14. CxoListFitsCtor took an initializer_list constructor with more than one parameter (basic_string (initializer_list<_CharT>, const _Alloc & = _Alloc ())) as fitting without checking the elements, and a constructor template whose arity fits as fitting without deduction. So { s1, s2 } converted to std::string as well as to std::vector<std::string>, and cmake's cmSystemTools::RunSingleCommand ({ *pkgcfg, pcvar, "pkg-config" }, ...) was ambiguous (cmCMakePkgConfigCommand.cxx:99, cmExtraSublimeTextGenerator.cxx:464). The initializer_list check now runs when the other parameters are defaulted, and a constructor template that fits by arity must also deduce from the elements and take them as its specialization's parameters (tried as a SFINAE probe). cmExtraSublimeTextGenerator.cxx compiles. Not done: any using-declaration still makes a class take every list, so { 'h', 'i' } still converts to vector<string>. Narrowing that to inheriting constructors broke new_braced_init_calls_the_constructor_directly; see backlog bug-cxx17-full-ctor-check-of-vector-list-breaks-ptr-traits. Test test/cpp17/braced_list_to_string_or_vector_of_strings.cpp."
---
