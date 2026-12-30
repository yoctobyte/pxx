---
slug: bug-c-cxx17-json-pointer-unit-takes-53-minutes-to-compile
title: "C++17: nlohmann json's unit-json_pointer.cpp takes 53 minutes to compile (other units 2-5)"
track: C
prio: 30
type: bug
status: open
owner: ""
created: 2026-12-30
found-by: claude-cxx
summary: "unit.cpp + unit-json_pointer.cpp compiles in 3202 s on plexus (master 19e449a23d, busy box), RSS climbing past 1.8 GB at a steady rate; the binary is right (10/10 test cases, as g++). The other json units take 90-500 s. Something in this unit is superlinear: not located yet."
---

# Repro

    J=/data/tmp/testtmp/dupwt/repos/json   # nlohmann json, the dupwt corpus
    printf '#include "unit.cpp"\n#include "unit-json_pointer.cpp"\n' > jp.cpp
    pascal26 --cxx17 <the gxx15 flags of tools/cxx> \
      -DDOCTEST_CONFIG_SUPER_FAST_ASSERTS -DJSON_TEST_KEEP_MACROS \
      -DJSON_TEST_USING_MULTIPLE_HEADERS=0 -DJSON_NO_SIMD \
      -I$J/single_include -I$J/tests/thirdparty/doctest -I$J/tests/src jp.cpp jp.x

# What is known

- Not a hang: CPU at ~95% throughout, memory grows ~4 MB/s early and more
  slowly later; it finishes and the result runs correctly.
- json_pointer is json's most template-heavy unit after the parser tests
  (json_pointer<string> and json_pointer<basic_json::string_t> both,
  many operator/ and comparison overloads). A first guess is overload
  resolution or instantiation work repeated per call site; a profile
  (perf, or splitting the unit's TEST_CASEs) is the next step.
- Seen while checking the json units for the 31 Dec release; not a
  regression check (no earlier timing on record).

# Narrowed (30 Dec, seven, parts of the unit as scratch copies)

- unit.cpp + the unit's preamble alone: 50 s. Every TEST_CASE after the
  first: 273 s together. The first TEST_CASE ("JSON pointers"), split by
  sections: 95-332 144 s, 333-642 188 s, 643-877 121 s, 878-978 162 s,
  979-1045 82 s, 1120-1153 77 s; lines 1046-1119 ("usable as map key",
  "backwards compatibility and mixing") did not finish in 20 minutes.
- Outside doctest the same operations are quick (35-39 s each, with the
  header's 30 s): std::map<json::json_pointer, int>, json_pointer<json> and
  json_pointer<ordered_json> against json_pointer<std::string> (==, !=,
  contains, at, [], value).
- Under doctest, a CHECK (j.at (p) == j.at (pj)) plus CHECK_FALSE (p != pj)
  costs about 4 s per pair, linearly (1, 4, 8 pairs: 74, 85, 103 s). So
  the blow-up is a combination still to find in 1046-1119: next, those
  lines bisected inside the section (the ordered_json CHECKs, the
  is_same CHECKs, the nested SECTION).
- Timing scripts: ~/.claude/projects/-home-neo-pxx/scripts/jptime*-seven.sh.

# Narrowed further (30 Dec evening, plexus)

- Inside 1046-1119 the time is all in the mixed comparisons
  (`ptr == ptr_j`, `ptr_oj != ptr`, ... between json_pointer<std::string>,
  json_pointer<json> and json_pointer<ordered_json>): map key 36 s,
  is_same CHECKs 60 s, contains/at/[]/value 81 s, the comparisons 430 s.
- Not doctest: a file with only the json header and N such comparisons,
  as plain `bool r = (a == b) && ...;` statements, costs about 1.6 s per
  comparison (32 comparisons: 68 s, against 17 s for the header). Under
  CHECK about 2-3 s each (8, 16, 32 checks: 49, 67, 123 s). Linear, not
  quadratic: every call site pays the whole cost again.
- Likely cause: overload resolution for operator== on a json_pointer<J>
  finds, through ADL (J = basic_json is an associated class), every
  hidden-friend operator== template of basic_json, and checks the
  conversion json_pointer -> basic_json through basic_json's constructor
  template and its SFINAE traits, with nothing cached between call sites
  (pxx has no deduction or substitution cache). A cache keyed by
  (template, argument types) -> deduced result would fix the whole class.
- Next: profile one such file with an FPC -g build of the compiler under
  gdb sampling (perf is not allowed on plexus) to confirm which step
  repeats. Probe files: scratchpad jpb/ (e0*.cpp, p32.cpp), recreate from
  this description if swept.

# Fixed (30 Dec night; lands after the RC pin)

Profiled with an FPC -g build of the compiler under gdb sampling:
- CxsOverloadSet's duplicate check resolved CxsTarget again for every
  item already in the set: an operator's set in a namespace full of
  friend copies cost that squared (128 of 150 samples). Now one
  CxsTarget per entry and a hash set.
- The template clone maps (CxiNodeMap, CxiScopeMap, CxiDeclMap) were
  indexed by the old number: every clone grew a fresh map to twice the
  unit's node count. Now small hash tables.
- CxtInstFriends walked the whole namespace per class instance; now a
  candidate chain per namespace, updated incrementally.
unit-json_pointer.cpp: 3202 s -> 268 s, 10/10 SAME as g++; allocator
382 -> 282 s, udt 183 -> 129 s. Objects byte-identical on the probes.
