---
title: "C++17: after a name-index rehash an implicit class instance hid its template"
status: done
owner: claude-dupwt
area: cxx17-frontend
created: 2026-12-12
summary: "FIXED 2026-12-13. The class instantiation path (CxtInstantiateClass, the cskClass CtDeclScoped one) created the instance without a scope, then set CtDScope to the template's, without cdfNoLookup. The function-template instance path already sets it, with the reason: a rehash of the name index files every decl that has a scope and lets the newest per (scope, name) win. With a big enough translation unit (#include <functional>), `std::pair` then named some implicit pair<...> instance, not the template: `std::pair (s, 'c')` was 'no viable function for a call to pair', while an explicit `std::pair<std::string, char> (...)` worked. Class instances now carry cdfNoLookup too. Found while adding class template argument deduction; covered by test/cpp17/class_template_argument_deduction_through_guides.cpp, which includes <functional> for that reason."
---
