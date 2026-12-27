/* --freestanding: a static initialiser that is integer arithmetic on an
   address cast to an integer is a relocation with a byte addend. Linux's
   TOP_OF_INIT_STACK, `(unsigned long)&init_stack + sizeof(init_stack) - 0`
   (cpu_current_top_of_stack in arch/x86/kernel/cpu/common.c). */
unsigned long init_stack[2048];
long x;
unsigned long top = (unsigned long)&init_stack + sizeof(init_stack) - 0;
unsigned long xp = (unsigned long)&x + 24;
unsigned long xm = (unsigned long)init_stack - 8;
