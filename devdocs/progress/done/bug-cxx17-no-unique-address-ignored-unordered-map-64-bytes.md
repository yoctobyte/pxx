---
title: "C++17: `[[no_unique_address]]` was ignored, so std::unordered_map was 64 bytes against g++'s 56"
status: done
owner: claude-dupwt
area: cxx17-frontend
created: 2026-12-12
summary: "FIXED 2026-12-12. ninja's ninja_test crashed with pxx's build_log.o beside g++'s objects. libstdc++ 15's _Hashtable_ebo_helper holds its hasher and key-equal in a `[[__no_unique_address__]]` member, and pxx laid that member out with a byte of its own. Five parts. The parser now records the attribute as cdfNoUnique, also when it comes before the decl-specifiers. CxaLayout places such a member like an empty base: at offset 0, moved on only by a clash with an empty subobject of the same type. CxrIsEmpty counts a class whose only data member is one of these as empty. __is_empty of a specialization that is not instantiated yet (std::equal_to<int>) resolves it first; before, it answered 0. The emitted C struct groups members at the same offset in a union. The constructors, the implicit copy/assign and list init store nothing into an empty-class member, because its byte may belong to another member. Test test/cpp17/no_unique_address_and_pattern_enumerators_keep_gxx_layouts.cpp."
---
