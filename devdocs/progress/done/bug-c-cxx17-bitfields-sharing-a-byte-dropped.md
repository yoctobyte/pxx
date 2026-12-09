---
title: "C++17: a bit-field sharing bytes with the one before it was dropped from the emitted C struct"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: `unsigned m_alloc : 31; unsigned m_using_auto_storage : 1;`

The struct emitter (cxx_emit.inc) writes members in offset order and
tracks its position in whole bytes. After a bit-field it rounded up to
the next byte, so the next bit-field of the same run, whose byte offset
was behind that position, was skipped as if it overlapped. Any struct
with two bit-fields in one byte lost the second, and the C compiler then
reported "no member named ...". gcc's vec_prefix
(`m_using_auto_storage`) hit this in rtl-error.cc and
analyzer/program-point.cc.

The emitter now tracks the bit after the last bit-field of a run
(`bitEnd`). The next bit-field continues the run, with an unnamed
bit-field for any gap, until a non-bit-field member or a base ends it.

Test: `test/cpp17/bitfields_sharing_a_byte.cpp` in the `--cxx17` row,
which covers mixed widths, `: 0` and a char between runs, matching g++.

Not fixed here: a bit-field in a class derived from a POD class with a
bit-field (`struct B { unsigned x : 3; }; struct D : B { unsigned y : 4; }`)
gives sizeof(D) 4 where g++ gives 8 (see the backlog ticket
bug-c-cxx17-bitfield-after-pod-base-reuses-tail-padding).
