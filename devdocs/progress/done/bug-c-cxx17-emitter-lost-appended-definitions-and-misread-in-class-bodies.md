---
title: "--cxx17 emitter: lost appended definitions, in-class bodies misjudged, catch-by-value skipped the copy constructor"
status: done
owner: claude-dupwt
track: C
area: c
---

## Problem (found 2026-12-09, claude-dupwt, on enabling exception registration)

1. **Lost definitions.** `CxgFuncs := CxgFuncs + ... + CxgDtorCall(...)`
   reads CxgFuncs, then CxgDtorCall appends an implicit destructor to it,
   and the assignment writes back the old text plus the line. The implicit
   destructor's definition is lost. With EH registration on (dtor thunks),
   cpp_copy_ctor failed at load: "undefined symbol: cximpl_dtor_cx5Named".
   CxgArrDtor, a global's initializer and cxx_eh's CxgEhDtorThunk had the
   same shape.
2. **In-class bodies misjudged.** CxgDefinedInClass compared
   `CtDTok[CtDBody[d]]`, a node id used as a declaration index, so an
   in-class member was or was not `static` depending on unrelated
   numbering. cpp_multiple_inheritance passed or failed by whether the
   source path was absolute: a non-static prototype followed by a static
   definition left `_ZNK5Shape7cornersEv` undefined.
3. **Catch by value.** A by-value catch parameter was copied with the
   implicit member-wise copy (CxgImplCopy), skipping a user copy
   constructor. A `throw` read the type of the throw node (void), not the
   operand.

## Fix

1. Compute the emitting call into a local first, then append.
2. Use `CtNTok[CtDBody[d]]`.
3. CxgEhBindParam uses CxgCopyPart (user copy ctor, implicit copy, or
   memcpy). CxgEhThrow takes the operand's type and builds the object in
   place through CxgInitInto.

## Test

The `--cxx17` Makefile row (7 old C++ rows, equal to g++) runs with EH
registration on. The eh_basics program (workstream C wires it) equals g++.
