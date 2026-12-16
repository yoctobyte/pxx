---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: a member of an explicit specialization written short of a defaulted parameter mangled without the default
---

`template <typename T, typename Enable = void> struct format_provider {};` then `template <> struct format_provider<json::Value> { static void format (...); };`: the specialization keeps its arguments as written, so its out-of-class member was _ZN4llvm15format_providerINS_4json5ValueEE6format..., while every user, naming format_provider<Value> through the template, completes the arguments and calls ...ValueEvE6format... (as g++ defines it). A unit that also used the specialization got it right by accident. llvm JSON.cpp's and Chrono.cpp's format_provider<...>::format were undefined for SupportTests. CxbNestedName now completes such a specialization's arguments (CxtCompleteArgs) for the mangling, leaving the decl's list alone.

Checked across two units (the row is one): d.cpp defines the member, u.cpp calls it, g++-linked. latest-807251e6f7: undefined reference; now 42 like g++.

Test: cpp17/explicit_specialization_short_of_a_defaulted_parameter_mangles_the_default.
