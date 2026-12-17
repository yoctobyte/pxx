---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: new T[n] () and new T[n] {} did not zero their elements; LLVM's APInt read heap garbage (APIntTest 37 failures + 3 hangs)
---

# Value-initialized array new left its elements uninitialized

`new T[n] ()` and `new T[n] {}` value-initialize every element. For a
scalar or an aggregate that means zero; for a class whose default
constructor is not user-provided it means zero, then the implicit
constructor. CxgNewExpr honoured the `()` (CtNIVal bits) only for the
single-object form. The array forms called `_Znam` and nothing else.

LLVM's `APInt` gets its words from `getClearedMemory`, which is
`new uint64_t[numWords] ()`. A 65-bit APInt built as zero kept whatever the
heap held in its second word, so `countl_zero ()` returned 4294967250.
In ADTTests, APIntTest went from 66/106 to 106/106. The three "hangs" were
loops running on garbage. `SolveQuadraticEquationWrap` now passes, but
it takes 33 s against g++'s 2.3 s.

Fix: compiler/cxx_emit.inc CxgNewExpr. The counted and the constant-bound
array forms memset the block when value-initialized. The class-array form
memsets before the array constructor when CxgValueInitZeroes holds.

Test: test/cpp17/value_initialized_array_new_zeroes_its_elements. It reuses
a block dirtied with 0x5a. Before the fix it printed 16 non-zero elements.
