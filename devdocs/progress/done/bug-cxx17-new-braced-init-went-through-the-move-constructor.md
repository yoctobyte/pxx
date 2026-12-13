---
title: "C++17: `new T{x}` passed the braced list to the constructors as one argument"
status: done
owner: claude-dupwt
area: cxx17-frontend
created: 2026-12-12
summary: "FIXED 2026-12-13. googletest 1.15's RegisterTest does 'new FactoryImpl{std::move(factory)}' (explicit FactoryImpl(Factory), base TestFactoryBase with a deleted copy). CxsNew handed the braced list to constructor resolution as one argument. The implicit move constructor took it, through the explicit constructor, and its body called the deleted base copy: leveldb_tests' link had 'undefined TestFactoryBase::TestFactoryBase(const TestFactoryBase&)'. For a class with user constructors and none taking initializer_list, the list's elements are now the arguments ([dcl.init.list]/3.7). new std::vector<int>{3} still takes the initializer_list. Test test/cpp17/new_braced_init_calls_the_constructor_directly.cpp."
---
