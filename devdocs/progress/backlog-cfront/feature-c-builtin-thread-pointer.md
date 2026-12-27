# C: `__builtin_thread_pointer` is not known

Found by llvm census 4 (2026-12-27), tools/llvm-exegesis/lib/BenchmarkRunner.cpp:529:

    reinterpret_cast<uintptr_t>(__builtin_thread_pointer()) + __rseq_offset

pxx: `call to undeclared function: __builtin_thread_pointer`. gcc returns the
thread pointer (x86-64: `mov %fs:0, reg`; aarch64: `mrs reg, tpidr_el0`;
riscv: `tp`). The C++ front end passes the call to the C stage, which has no
such builtin.

Lane: C front / codegen (frank-user, pxx2).
