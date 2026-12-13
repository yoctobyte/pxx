---
title: "C++17: an enumerator of a class template's pattern kept the first instance's value, and std::string after <unordered_map> was 24 bytes"
status: done
owner: claude-dupwt
area: cxx17-frontend
created: 2026-12-12
summary: "FIXED 2026-12-12. ninja's BuildLog::LogEntry was 48 bytes under pxx and 56 under g++, so BuildLogTest failed with mixed objects. The cause was basic_string's `enum { _S_local_capacity = 15 / sizeof(_CharT) }`. An array bound in the pattern names the pattern's enumerator, which CxtArrayBound folds under each instance's arguments. CxeEnumerator memoized the value by declaration, so the first fold, under wchar_t (3), stuck. Every later std::string then had a 4-byte _M_local_buf. This only showed once <unordered_map> had instantiated basic_string<wchar_t> first. An enumerator of a pattern (not instantiated, under a template scope) is no longer memoized. Test test/cpp17/no_unique_address_and_pattern_enumerators_keep_gxx_layouts.cpp (BS<char>/BS<int> and sizeof(std::string))."
---
