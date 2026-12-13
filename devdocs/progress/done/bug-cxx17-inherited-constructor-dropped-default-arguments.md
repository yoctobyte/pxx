---
title: "C++17: a constructor inherited by `using Base::Base;` dropped its default arguments"
status: done
owner: claude-dupwt
area: cxx17-frontend
created: 2026-12-12
summary: "FIXED 2026-12-13. CxsMakeInherited synthesizes each inherited constructor as D (params) : Base (params) {}, but gave its parameters no defaults. So `D d (5)` through `using B::B;` with B (int, int = 2) had no viable constructor: llvm's StringMapEntry<std::nullopt_t> (key.size ()) through StringMapEntryStorage<std::nullopt_t> (size_t, std::nullopt_t = std::nullopt) failed at StringMapEntry.h:126 (FileCollector.cpp, TarWriter.cpp, both compile now). Each synthesized parameter now takes the base parameter's default expression. Test test/cpp17/inherited_constructor_keeps_default_arguments.cpp."
---
