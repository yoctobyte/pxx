---
title: "C++17: `const T (&)[N]` did not deduce from a non-const array (std::size of a char buffer)"
status: done
owner: claude-dupwt
area: cxx17-frontend
created: 2026-12-12
summary: "FIXED 2026-12-13. CxtDeduceArg strips a reference parameter's own cv off the argument, but an array's const sits on its element: `const T (&)[N]` against `char[20]` deduced `const T` from `char` and failed. So std::size (buf) had no viable function for any non-const array (llvm NativeFormatting.cpp, Signals.inc); it was long-standing, in every frozen build tried. The argument's element now takes the parameter's element cv first, as the pointer case already did. Test test/cpp17/array_reference_to_const_elements_deduces_from_plain_array.cpp."
---
