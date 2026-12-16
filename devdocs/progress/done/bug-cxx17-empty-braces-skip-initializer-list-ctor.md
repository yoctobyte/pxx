---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: an empty braced list skipped the initializer-list constructor even for a class with no default constructor
---

[over.match.list]/1: the initializer-list phase is skipped for {} only when the class has a default constructor. llvm json::Value has none but has Value(std::initializer_list<Value>), so Value D = {} and Value({{{}}}) had no viable function (JSONTest, MustacheTest). New CxsHasDefaultCtor; both list-constructor paths (declaration and expression) use it.

Test: cpp17/empty_braces_use_the_initializer_list_constructor_without_a_default_constructor.
