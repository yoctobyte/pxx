---
title: "C++17: a closure type was taken as constructible from any braced list"
status: done
owner: claude-dupwt
created: 2026-12-12
area: cxx17-frontend
summary: "CxoListFitsCtor returns true for a class whose scope declares no constructor, and a closure's does not. `std::set<AD, std::function<...>> d{ { ... }, lambda }` therefore tied with set's iterator-range constructor template (InputIt deduced as the closure type, the braced list 'converting' to it), and pxx said 'ambiguous for a call to set' (cmake's cmListCommand.cxx:514, cmGeneratorExpressionNode.cxx:1530). A closure now fits a braced list only as a single element of its own type."
---

Test: test/cpp17/closure_type_is_not_constructed_from_a_braced_list.cpp
(g++: `AB:0 APPEND:1 PREPEND:1 3`).
