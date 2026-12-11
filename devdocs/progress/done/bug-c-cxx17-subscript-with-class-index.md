---
title: "C++17: an array subscript with a class-typed index"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

CxsIndex left a class-typed index unconverted, so the C subscript used the
object's address: gcc's GET_MODE_CLASS (Pmode) = mode_class[scalar_int_mode]
read far out of bounds and pxx-built cc1 crashed in
init_derived_machine_modes. The index now goes through its conversion
function (CxsClassToScalar), as [over.built]/14 says.
Test: cpp17/subscript_with_class_index.
