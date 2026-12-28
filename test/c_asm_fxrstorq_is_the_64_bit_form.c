/* gas reads the q of the FPU state saves and restores as their 64 form
   (REX.W): the fpu/legacy.h restore of Linux, written fxrstorq, is fxrstor64.
   pxx dropped the suffix and wrote plain fxrstor. A plain spelling stays plain. */
struct fx { char b[512]; } __attribute__((aligned(16)));
void r(struct fx *f) { __asm__ volatile("fxrstorq %[f]" : "=m"(*f) : [f] "m"(*f)); }
void s(struct fx *f) { __asm__ volatile("fxsaveq %[f]" : [f] "=m"(*f)); }
void x(struct fx *f) { __asm__ volatile("xrstorq %[f]" : : [f] "m"(*f), "a"(-1), "d"(-1)); }
void y(struct fx *f) { __asm__ volatile("fxrstor %[f]" : : [f] "m"(*f)); }
