---
slug: bug-c-a-function-with-more-than-72-parameters-is-refused
track: C
prio: 30
type: bug
status: done
created: 2026-12-24
owner: claude-dupwt
summary: "MAX_PROC_PARAMS 72 -> 160; a gtest Values(...) pack in LLVM takes 145"
---

# A function with more than 72 parameters is refused

"C function definition: more than 72 parameters not supported", from llvm's
unittests/TargetParser/CSKYTargetParserTest.cpp: one testing::Values(...) with
145 arguments (TargetParserTest.cpp has one of 89). Reported by the pxx
session.

MAX_PROC_PARAMS is the stride of the per-parameter columns, so raising it costs
memory. Measured on a self-build, 72 against 128: 429 against 469 MB, and no
difference in time (65-71 s against 66-68 s). It is 160 now.

Test: c_function_with_150_parameters (same as gcc on x86-64, i386, aarch64).
The CSKY test itself has not been rerun.
