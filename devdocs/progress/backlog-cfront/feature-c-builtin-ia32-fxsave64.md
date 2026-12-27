# C: __builtin_ia32_fxsave64 (and fxrstor64)

Found by llvm census 4 (2026-12-27), tools/llvm-exegesis/lib/X86/Target.cpp
(with the X86 tablegen output generated):

    pascal26:1530: error: call to undeclared function: __builtin_ia32_fxsave64

gcc's <fxsrintrin.h> `_fxsave64 (void *p)` is `__builtin_ia32_fxsave64 (p)`
(`fxsave64 (p)`, 512 bytes at a 16-aligned p); `_fxrstor64` the same with
fxrstor64. Same lane as feature-c-builtin-thread-pointer.md (BenchmarkRunner).
