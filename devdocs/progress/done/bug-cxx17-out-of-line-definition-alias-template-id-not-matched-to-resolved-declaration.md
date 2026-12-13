---
title: "C++17: an out-of-line definition spelling an alias template-id was not matched to a declaration sema had resolved"
status: done
owner: claude-dupwt
area: cxx17-frontend
created: 2026-12-12
summary: "FIXED 2026-12-13. CpSameRedeclType compared a parameter written as an alias template-id (llvm::sys::TimePoint<>, an alias of std::chrono::time_point<system_clock, D>) only as written. It expands aliases only of member types (CxtAliasType), because instantiating at parse time can be too early. When sema had already prepared the class (CxsPrepClass, reached at parse time through a member alias of an instance that takes sizeof of it: VirtualFileSystem.h's FileSystemList::reverse_iterator), the declaration's parameter was the time_point instance and the definition's still the template-id. Unmatched, Status::Status (..., sys::TimePoint<> MTime, ...) became a second constructor and `Status (...)` was ambiguous (VirtualFileSystem.cpp:75; it now stops later, in std::map). A new parser hook, CxtAliasIsInstance, substitutes the alias's arguments (defaults filled in) into its target's template-id arguments without instantiating the target, and compares them with the instance's. Test test/cpp17/out_of_line_definition_alias_template_id_against_resolved_parameter.cpp."
---
