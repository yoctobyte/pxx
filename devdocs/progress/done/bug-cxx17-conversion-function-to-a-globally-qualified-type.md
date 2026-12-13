---
title: "C++17: `operator ::ns::T ()` (a conversion to a ::-qualified type) did not parse"
status: done
owner: claude-dupwt
area: cxx17-frontend
created: 2026-12-12
summary: "FIXED 2026-12-13. googletest 1.15's gmock-matchers.h:483 'template <typename T> operator ::testing::Matcher<T>() const'. CpParseQualifier took 'operator' as a qualifier name ('operator is not a namespace or class'), and the operator-name parser then took '::' as the operator's punctuator. Both now leave it to the conversion-type path. Every leveldb gmock unit failed here. Test test/cpp17/conversion_function_to_a_globally_qualified_type.cpp."
---
