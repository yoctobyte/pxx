---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: a noexcept constructor's guard frame was entered after its prologue, so an exception from a member's or base's construction escaped instead of calling std::terminate
---

# A noexcept constructor's guard started after the prologue

CxgFunction emits the noexcept guard (`pxx_cxx_frame ehnx;
pxx_cxx_noexcept_enter (&ehnx);`) as the first line of the body. The
constructor prologue (bases, members, mem-initializers) is placed before
the body. So the prologue ran unguarded. An exception from a member's or
base's constructor, or from a mem-initializer expression, left the
noexcept constructor, and an outer handler caught it. [except.spec]/5
says std::terminate. Found while testing the guard elision: the published
compiler printed "escaped" for all three cases.

Fix: compiler/cxx_emit.inc CxgFunction. The guard line is cut out of the
body and emitted before the prologue, in both the base-object and the
complete-object flavours.

Test: test/cpp17/noexcept_constructor_whose_member_or_base_throws_terminates.
The published compiler fails on it.
