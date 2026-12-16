---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: a named field of an unnamed struct in a class template kept the pattern struct: 0 bytes, the next member overwritten
---

SILENT before 9904050ea3, which made it an error. llvm Endian.h's packed_endian_specific_integral has `struct { alignas (ALIGN) char buffer[sizeof (value_type)]; } Value;`. CxtCloneMembers mapped only an anonymous member's `__anon_` field to the clone of its unnamed class; a named field (Value) kept the pattern's class, whose bound `sizeof (value_type)` was never substituted. It was laid out 0 bytes, and writes through it overwrote what followed: latest-807251e6f7 printed sizes 0 0 4 and the neighbour 353769240 instead of 5. MD5, SHA1, SHA256, SipHash, xxhash, ARMWinEH, EndianTest, MD5Test and BinaryStreamTest (llvm census) all use it. Now any field typed as an unnamed class declared in the pattern takes that class's clone.

Test: cpp17/field_of_an_unnamed_struct_in_a_class_template_is_substituted.
