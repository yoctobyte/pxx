---
title: "C++17: a pointer to a base's member did not convert to a pointer to a derived class's member"
status: done
owner: claude-dupwt
created: 2026-12-12
area: cxx17-frontend
summary: "[conv.mem]/2 was missing ('B::* -> D::* not yet' in CxoIcs), so pxx said 'no viable function' for any call that needed the conversion. cmake's cmCMakePkgConfigCommand.cxx:614 binds &ExtractArguments::SetEnvMode, declared in CommonArguments. The conversion is a standard conversion now. The emitter adds the base's offset: to a data member's offset (-1, null, stays null), or twice that to a member function pointer's this adjustment. cmCMakePkgConfigCommand compiles."
---

# Fix

- compiler/cxx_overload.inc (CxoIcs, member-pointer target): the member
  types must be the same, and the source class must be a base of the
  target class. Conversion rank.
- compiler/cxx_emit.inc (CxgCastExpr): when the classes differ and
  `CxgBaseOff(derived, base)` is not 0, the value goes through
  `cxmp_adj(v, off)` or `cxmfp_adj(x, 2*off)`. Both are emitted with
  cxmfp's helpers. A null member function pointer has p = 0 and an even
  a, so it stays null.

# Test

test/cpp17/pointer_to_base_member_converts_to_pointer_to_derived_member.cpp
puts the base at a nonzero offset (behind a polymorphic first base). g++
prints `10 14 11 10 8 0` and `121`.

While writing it I found a separate bug:
bug-cxx17-member-function-pointer-call-declares-alias-parameter-as-int.
