---
title: "C++17: an out-of-line definition was not matched to a declaration spelling a parameter through an inherited member alias"
status: done
owner: claude-dupwt
area: cxx17-frontend
created: 2026-12-12
summary: "FIXED 2026-12-13. llvm CommandLine.h declares parser<unsigned>::printOptionDiff (const Option &, unsigned V, OptVal Default, size_t) const, OptVal being basic_parser<DataType>'s `using OptVal = OptionValue<DataType>`, found in the base instance. The parser kept the parameter as typename basic_parser<unsigned>::OptVal (ctkDependent). CommandLine.cpp's definition spells it OptionValue<T> (ctkSpecial). CpSameRedeclType did not match them, the definition became a second function, and OptionDiffPrinter's call (CommandLine.h:1243) was ambiguous between two identical signatures. A new parser hook, CxtMemberAliasType, expands typename Q<args>::name for concrete args when name in Q's primary pattern is an alias of a template-id: it substitutes Q's arguments into that template-id without instantiating, and leaves alone a Q that has explicit or partial specializations. CommandLine.cpp compiles. Test test/cpp17/out_of_line_definition_matches_an_inherited_member_alias_parameter.cpp."
---
