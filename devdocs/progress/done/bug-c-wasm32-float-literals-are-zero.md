---
track: C
type: bug
prio: 60
status: done
found: 2026-12-23
found-by: the regression runs on seven (run 15)
summary: "On wasm32 `2.5f` was 0, silently; NAN and INFINITY too since they are float literals."
---

# wasm32: float literals are zero

A float constant's IR value is the bits of the double on every backend.
WasmEmitConstInt took the low 32 of them as the f32. It converts now.

Test: c_wasm32_float_literals, and c_wasm32_math in c_wasm32_variadic's job.
