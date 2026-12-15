---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: a copy/move constructor or assignment defaulted out of class was emitted static where used, or not at all; ctest failed to link (cmUVJobServerClient's move ctor and operator=)
---

# Out-of-line defaulted copy/move specials not exported

Reported by pxx2 from the ctest link on 307ac34a5a.
`cmUVJobServerClient::cmUVJobServerClient (cmUVJobServerClient &&) noexcept
= default;` and the matching move assignment were undefined for
cmCTestMultiProcessHandler. pxx emitted the move constructor only as a
local `t` symbol, and the assignment not at all.

## Cause

A special member defaulted at its out-of-class definition is user-provided
([dcl.fct.def.default]/5), so that file holds its one external definition.
The parser handled this only for destructors and default constructors,
which it gives an empty body. A defaulted copy or move constructor or
assignment was left to CxgDefaultedSpecial, which emits the implicit
version `static`, and only where something calls it.

## Fix

- **Parser:** an out-of-class `= default` marks the declaration as written
  out of line (CpSetAlt).
- **Emitter:** new CxgDefaultedOutOfLine checks for it (skipping template
  instances). CxgDefaultedSpecial then emits the function without
  `static`; the emit loop emits both constructor variants (C1 and C2) or
  the assignment.
- **Sema:** these declarations become roots, so they are emitted whether
  or not the file uses them.

Test: test/cpp17/defaulted_out_of_class_is_this_units_definition.cpp, now
with a pimpl move pair and a copy pair. nm shows the same 12 exported
symbols for g++ and pxx; frozen latest-307ac34a5a exports only the 6 it
had before.
