/* i386 inline asm forms of Linux's 16-bit setup that cannot run in user
   mode, checked by their bytes against gcc -m32's object: mov to and from
   %cr0, the far call and jump through memory (w and l forms), and push/pop
   of the segment registers in both widths. Never called. */
void encodings(void)
{
    asm volatile("mov %cr0, %eax\n\t"
                 "mov %eax, %cr0\n\t"
                 "mov %cr3, %ecx\n\t"
                 "mov %edx, %cr4\n\t"
                 "lcallw *(%eax)\n\t"
                 "lcalll *(%edx)\n\t"
                 "ljmpw *(%ecx)\n\t"
                 "ljmpl *(%ebx)\n\t"
                 "pushw %es\n\t"
                 "popw %es\n\t"
                 "pushw %fs\n\t"
                 "popw %gs\n\t"
                 "push %ds\n\t"
                 "pop %ds\n\t"
                 "push %gs\n\t"
                 "pop %fs");
}
