/* Operand-less system instructions in GNU inline asm, as Linux 6.18's
   headers write them: AMD's monitorx/mwaitx (mwait.h, used by
   arch/x86/lib/delay.c), serialize, wbnoinvd, vmcall and vmmcall. The
   object is only read, never run.
   bug-c-inline-asm-has-no-monitorx-mwaitx */
void wait_x(const void *p, unsigned int ecx, unsigned int edx, unsigned int ebx)
{
    asm volatile("monitorx" :: "a" (p), "c" (ecx), "d" (edx));
    asm volatile("mwaitx" :: "a" (0), "b" (ebx), "c" (ecx));
    asm volatile("serialize" ::: "memory");
    asm volatile("wbnoinvd" ::: "memory");
    asm volatile("vmcall");
    asm volatile("vmmcall");
}
