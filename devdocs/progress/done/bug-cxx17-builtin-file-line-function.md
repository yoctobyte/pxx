---
title: "C++17: __builtin_FILE, __builtin_LINE and __builtin_FUNCTION are not known"
status: done
priority: 80
area: cxx17-frontend
created: 2026-12-23
---

gcc's dumpfile.h and gimple.h use them as default arguments: 19 of the first
470 files of gcc 15 stopped on "call to undeclared function: __builtin_FILE".
In a default argument they give the caller's location, so each call gets its
own literal. Row cpp17/builtin_file_line_function_in_a_default_argument.

Left: in a function template g++ prints `tf<int>`, pxx `tf`.
