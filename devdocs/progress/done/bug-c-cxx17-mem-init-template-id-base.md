---
title: "C++17: a mem-initializer naming a template-id base was \"a non-class\""
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: `function_summary<thunk_info *> (table, ggc)`

In a non-template class, a mem-initializer naming its base by a
template-id kept the unresolved template-id type, and `CxsMemInits`
rejected it: "a mem-initializer names a non-class". This hit 10 gcc
census files: function_summary, call_summary, fast_function_summary,
auto_vec, and generic_wide_int's `storage (x)`. The type is now resolved
to its instance first (a partial specialization's instance included).

Test: `test/cpp17/mem_init_template_id_base.cpp` in the `--cxx17` row.
All 10 files get past it.
