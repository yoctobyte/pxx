# C: a named label inside a function's inline asm

```c
extern void int3_selftest_ip(void); /* defined in asm below */
static noinline void int3_selftest(void)
{
	asm volatile ("int3_selftest_ip:\n\t"
		      "    int3; nop; nop; nop; nop\n\t" : ...);
}
... (unsigned long)&int3_selftest_ip ...
```

Linux's arch/x86/kernel/alternative.c defines a symbol in the middle of a
C function's code and takes its address from C. pxx refuses: "inline asm
template defines the label "int3_selftest_ip", which is not supported --
only numeric local labels are".

What it needs: a symbol at a code offset inside a routine. The C side
already sees `int3_selftest_ip` as a declared function, so the address
has to resolve to that position (a local symbol, as gas makes it without
.globl). The care is in function-sections and DCE, which cut and drop by
routine ranges: an alias inside another routine's range must move with
that routine and must not start a section of its own.

Found during goal-compile-linux-tinyconfig (the last alternative.c
blocker after int3_magic, 2026-12-27).
