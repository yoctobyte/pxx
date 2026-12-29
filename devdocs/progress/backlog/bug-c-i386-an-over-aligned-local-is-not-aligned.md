# bug: i386, an over-aligned local is not aligned

Found 2026-12-29 while testing -fcf-protection
(test/c_cf_protection_marks_every_function_entry.c).

    static int aligned_local(void)
    {
        _Alignas(64) char buf[64];
        memset(buf, 7, sizeof buf);
        return buf[63] + (int)((unsigned long)buf % 64);
    }

x86-64 gives 7: the frame-align stub (CEmitFrameAlignStub,
feature-c-an-over-aligned-local-is-not-aligned) makes rbp a multiple of 64.
`--target=i386 -O2` gives 31: buf sits 24 bytes past a 64-byte boundary.
Same with the compiler before 9b53a681ad and without -fcf-protection, so it
is not new. The i386 prologue (EmitProcPrologue's TARGET_I386 branch) has
no stub of its own, and CEmitFrameAlignStub emits the x86-64 one only.

Wanted: the same stub for i386 (push ebp; mov ebp,esp; and esp,-N;
sub esp,N-8; call body; leave; ret), with the stack parameters read
through the saved ebp, as on x86-64. Test: the function above prints 7 on
qemu-i386.
