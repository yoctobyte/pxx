---
title: "C++17: a switch on a class-typed condition"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

The switch condition was only promoted when arithmetic; a class object
(scalar_float_mode, with operator machine_mode) went into the C switch as a
struct. gcc's default_libgcc_floating_mode_supported_p returned false for
SFmode, so cc1 made no _FloatN types and crashed in
ix86_init_builtin_types. The condition now converts through its conversion
function (CxsClassToScalar). Test: cpp17/switch_on_class_condition.
