---
title: "C++17: a friend function declared in its class and defined at namespace scope was never emitted"
status: done
owner: claude-dupwt
area: cxx17-frontend
created: 2026-12-12
summary: "FIXED 2026-12-12. googletest's MakeAndRegisterTestInfo is a friend of TestInfo, defined in gtest.cc, and it was missing from gtest-all.o, so ninja_test did not link. CxsIsOneDefinition excluded every cdfFriend function. Only a friend defined in its class (a hidden friend, which is inline) is excluded now; CxsFriendDefinedInClass checks whether the parameter scope's parent is a class. Hidden friends are now emitted static (local, `t`); they were global `T`. g++ gives them a weak `W`, and static keeps two objects from clashing. Test test/cpp17/no_unique_address_and_pattern_enumerators_keep_gxx_layouts.cpp (fr::make, fr::peek)."
---
