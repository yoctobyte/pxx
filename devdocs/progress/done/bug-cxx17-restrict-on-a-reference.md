---
title: "C++17: `T & __restrict r` (restrict on a reference) did not parse"
status: done
owner: claude-dupwt
area: cxx17-frontend
created: 2026-12-12
summary: "FIXED 2026-12-12. GNU allows __restrict / __restrict__ after & and &&, and libstdc++'s <cxxabi.h> uses it (__do_upcast (..., __upcast_result& __restrict __result)). The declarator skipped only attributes after a reference, so the parse stopped at the name with expected `)`. Every unit that includes <cxxabi.h> failed: googletest, hence all 26 of ninja's test files. Both declarator loops in cxx_parse.inc now take CpParseCv after & and &&, as after *. Test test/cpp17/restrict_on_a_reference.cpp."
---

Found replaying ninja 1.12.1's tests through pxx (gtest includes cxxabi.h).
