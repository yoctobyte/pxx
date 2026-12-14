---
title: "C++17: explicit specializations of overloaded static member templates bound to the wrong template"
status: done
owner: claude-dupwt
created: 2026-12-12
area: cxx17-frontend
summary: "cmake's cmList.h specializes `template <class Type> static std::unique_ptr<TransformSelector> New(...)`, five overloads, out of class: `template <> inline std::unique_ptr<cmList::TransformSelector> cmList::TransformSelector::New<AT>(...)`. CxtRechainFuncSpecs compared type ids, and the qualified return type is another id for the same class, so every specialization stayed on the last New declared. They were defined under its name, and the calls (implicit instances with no definition) became `int` in the C stage: 'an assignment between a struct and a scalar' in cmListCommand and cmGeneratorExpressionNode. CxtSpecFitsTemplate now accepts CxtSameTypeLoose too (cv-qualifiers stay strict), and a specialization of a static member template is marked static. Without that, rechained, it took the call's first argument as its object."
---

Test: test/cpp17/explicit_specializations_of_overloaded_static_member_templates.cpp
(g++: `103 3 103`).
