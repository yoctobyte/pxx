---
slug: bug-cpp17-derived-pointer-to-const-base-ambiguous
track: C
prio: 5
type: bug
blocked-by: []
created: 2026-12-09
owner: pxx
summary: D* against f(const B*) and f(B*) was ambiguous; the less qualified target wins (gcc rtl.h INSN_UID, 27 files)
status: done
---

# Pointer conversions differing only in target cv

[over.ics.rank]/3.2.6: of two derived-to-base pointer conversions to the same base, the one to the less cv-qualified pointee is better. CxoBetterIcs now compares BaseCv.

Row: cpp17/template_gcc_shapes.
