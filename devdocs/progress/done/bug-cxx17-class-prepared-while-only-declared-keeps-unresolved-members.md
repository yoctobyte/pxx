---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: a class an instantiation prepared while it was only declared kept its later members unresolved; the C stage laid it out with int placeholders (cmake's class cmake 0x120 bytes, not 0x8a8)
---

# A class prepared while only declared keeps its later members unresolved

pxx2's cmake link: `cmake --version` segfaulted. In cmakemain.cxx's C,
`struct cx5cmake` had 34 members emitted as `int /* std::... */`
placeholders, and `cmGeneratedFileStream` was empty. The C stage sized
`cmake hcm(...)` at 0x120 bytes of stack, cmake::cmake (cmake.cxx, full
layout) wrote 0x8a8, and the writes landed in the next local.

## Cause

CxsResolveT of a class type prepares the class (CxsPrepClass resolves its
members' types). While cmMakefile.h was parsed, `FunctionBlockersType::size_type`
(a std::stack of unique_ptr<cmFunctionBlocker>) prepared cmFunctionBlocker.
Its signatures name cmMakefile, which prepared cmGlobalGenerator and then
cmake, which at that point was only forward-declared. cmake was marked
prepared with no members. The members declared later were never resolved,
so the layout failed on their unresolved template-ids, and the struct
emitter fell back to placeholders.

A second gap: cmGeneratedFileStreamBase, held by value in cmake, was
never prepared at all, because no code names its members.

## Fix

- CxsPrepClass does not mark a class (or union) prepared before its body
  is complete (cdfDefined) unless it is an instance.
- CxbLayout prepares the class before laying it out.

Test: test/cpp17/class_prepared_while_only_declared_gets_its_members_once_defined.cpp
(g++ and pxx: size 72, b at 64; frozen latest-602c5f7bf0: size 16, b at 12).
