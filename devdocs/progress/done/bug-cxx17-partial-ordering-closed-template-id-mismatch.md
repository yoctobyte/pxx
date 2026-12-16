---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: partial ordering compared a non-dependent template-id parameter by type index, so the substituted instance never matched the written template-id
---

condition_variable::wait_until(unique_lock<mutex> &, const time_point<steady_clock, D> &) was no more specialized than the (..., time_point<C, D>) overload: t1's unique_lock<mutex> came out of substitution as the instantiated class, t2's stayed as written, and the exact-match check failed both ways. Every wait_until was ambiguous (llvm unittests/Support/Threading.cpp), and so was gtest's GenerateNamesRecursively (None, std::vector<std::string> *, int) against (Types, ...) in every typed test. CxtAtLeastAsSpecialized now uses CxtSameTypeLoose.

Test: cpp17/partial_ordering_matches_a_closed_template_id_parameter_against_its_instance.
