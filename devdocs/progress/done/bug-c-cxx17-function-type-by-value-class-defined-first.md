---
title: "C++17: a by-value class in a function type is defined before the C uses it"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

CxgNeedType made a function type's return and parameter classes nothing at
all, so gcc's struct gcc_target (hooks taking scalar_mode by value) was
emitted before struct scalar_mode was defined. The C stage then passed the
incomplete by-value argument by address: pxx-built cc1 crashed in
ix86_scalar_mode_supported_p. A function type now needs its by-value
classes defined. Test: cpp17/function_pointer_by_value_incomplete_class.
