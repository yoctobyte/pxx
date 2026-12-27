# C inline asm: `leaq SYM@tpoff, %0` is rejected

Found by llvm census 4 (2026-12-27), tools/llvm-rtdyld/llvm-rtdyld.cpp:371:

    asm("leaq LLVMRTDyldTLSSpace@tpoff, %0" : "=r"(TLSOffset));

pxx: `C: inline asm template has trailing text after the operands of leaq`.
The source operand is a symbol with an `@tpoff` relocation suffix (x86-64
local-exec TLS offset), not a memory operand. gcc/gas accept it and emit an
R_X86_64_TPOFF32 relocation.

Lane: asm (pxx2). The C++ front end hands the asm statement through as is.
