# C: an asm "i" operand from a parameter of an always_inline function

Linux's `_static_cpu_has(u16 bit)` (arch/x86/include/asm/cpufeature.h) is
`static __always_inline` and passes `bit` to its asm as `"i"(bit)`,
`"i"(1 << (bit & 7))` and `"i"(&((const char *)boot_cpu_data.x86_capability)[bit >> 3])`.
gcc inlines it at every `static_cpu_has(X86_FEATURE_...)`, so the operand is a
constant there. pxx does not inline, so in the function's own body the
operand is a parameter.

Since cf0e1bdc6b pxx refuses this only when the body is kept
(CProcDeferredErr). Most kernel files never call it and compile. A file
that does call it (mm/vmalloc.c, arch/x86/kernel/pci-dma.c) stops with

    C: _static_cpu_has (line 101): inline asm operand "i" must be an integer
    constant expression (pxx does not inline always_inline functions, ...)

## Ways out

1. **Specialise per constant argument.** When a call passes constants for the
   parameters an always_inline body uses as "i", make a copy of the body in
   which those parameters are the constants: a definition parsed from the
   body's tokens with each such parameter token replaced by the literal (give
   up if the body assigns to it), under a new name, and call that. One copy
   per distinct argument tuple.
2. **Real inlining of always_inline at the AST level.** This is bigger, but it
   is what gcc does and what the kernel assumes in more places than this one.

The asm itself also needs a branch from `.altinstr_aux` back to asm goto's
exits and `jmp 6f` into `.altinstr_aux`: a relocation between code sections,
which CAsmEncodeSectioned does not make yet (it defers that case too).

goal-compile-linux-tinyconfig

## Done (2026-12-27)

Way 1, as a token pass: CRewriteAlwaysInlineImmediates copies a static
function whose asm reads a parameter as "i"/"n" once per distinct literal
argument, and the call names the copy. The cross-section branches were
handled at the same time: .altinstr_aux goes into the code behind a jump,
and the replacement's `jmp %l[t_no]` is a PC32 to the routine's label.
Tests: c_asm_immediate_specialised, c_asm_static_cpu_has. A call with a
non-literal argument still calls the original, which is refused if kept.
