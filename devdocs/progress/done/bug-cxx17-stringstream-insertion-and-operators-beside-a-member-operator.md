---
title: "C++17: `ss << 3` on a std::stringstream had no viable operator<<"
status: done
owner: claude-dupwt
area: cxx17-frontend
created: 2026-12-12
summary: "FIXED 2026-12-12; behind ninja's failing googletest test units (gtest-message.h:128). <iosfwd> forward-declares basic_iostream. An instance asked for before <istream> defines it was made and memoized from the bare declaration, with no bases and no members, for good. Member lookup on std::iostream / std::stringstream then never reached basic_ostream::operator<<. CxtInstantiateClass now makes no instance from a pattern that is only declared (no cdfDefined, no bases, no members, not a class body being parsed, and no partial or explicit specializations: hashtable_policy.h's _Rehash_base primary is declared only for its partial specializations) and returns incomplete, so a request after the definition makes the real one. An older gap, in pxx43 too. A class with its own member operator<< around the use (the test keeps that shape) was not part of the cause. Test test/cpp17/stringstream_insertion_and_operators_beside_a_member_operator.cpp."
---
