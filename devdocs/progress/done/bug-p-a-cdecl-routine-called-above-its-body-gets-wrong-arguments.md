---
slug: bug-p-a-cdecl-routine-called-above-its-body-gets-wrong-arguments
track: P
prio: 60
type: bug
status: done
created: 2026-12-30
summary: "A call to a cdecl routine written above its body (forward, or a unit's interface) used pxx's own convention: a Double argument arrived as 0, silently."
---

# A cdecl routine called above its body

The convention was recorded when the body was compiled, so an earlier call passed a Double in
an integer register while the body read xmm0: `Early(1, 0.5)` answered 1.0 for 1.5. On i386
the argument order differed too. The header records it now.

Test: `test/test_cdecl_record_parameters.pas`.
