---
summary: "The C front end has no _Float16 (nor __bf16): using one is an undeclared identifier. gcc gives it 2 bytes, passes it in xmm, and computes in float."
type: feature
track: C
prio: 15
status: open
created: 2026-12-23
found-by: claude-dupwt
tags: [cfront]
blocked-by: []
---
# C: the `_Float16` type

Split from feature-c-float16-complex-in-gccs-immintrin, which no longer needs
it. No program tried so far uses it outside gcc's own AVX512-FP16 headers.
