/* SPDX-License-Identifier: Zlib */
/* The x86-64 psABI defines only the low bits of a narrow return value: a
   _Bool or char in %al, a short in %ax. gcc-compiled callees leave the rest
   of %rax as garbage, and pxx compared the whole register, so `if (f ())`
   took the wrong branch. Found by linking cc1 from pxx and g++ objects. The
   callees below are hand-written to leave such garbage. Exit code 42. */
#if defined(__x86_64__)
__asm__ (".text\n"
         ".globl nb_false\nnb_false:\n movabsq $0x1234567800000000, %rax\n ret\n"
         ".globl nb_true\nnb_true:\n movabsq $0x1234567800000001, %rax\n ret\n"
         ".globl nb_sc\nnb_sc:\n movabsq $0x12345678000000f0, %rax\n ret\n"
         ".globl nb_uc\nnb_uc:\n movabsq $0x12345678ffffff80, %rax\n ret\n"
         ".globl nb_us\nnb_us:\n movabsq $0x123456780000fff0, %rax\n ret\n"
         ".globl nb_ss\nnb_ss:\n movabsq $0x123456780000fff0, %rax\n ret\n");
extern _Bool nb_false (void);
extern _Bool nb_true (void);
extern signed char nb_sc (void);
extern unsigned char nb_uc (void);
extern unsigned short nb_us (void);
extern short nb_ss (void);
/* through typed pointers: a call's type then comes from the pointer, as it
   does from the prototype for a call into a separately compiled object */
static _Bool (*f_false) (void) = nb_false;
static _Bool (*f_true) (void) = nb_true;
static signed char (*f_sc) (void) = nb_sc;
static unsigned char (*f_uc) (void) = nb_uc;
static unsigned short (*f_us) (void) = nb_us;
static short (*f_ss) (void) = nb_ss;

int main (void)
{
  int r = 0;
  long l;
  if (f_false ()) r |= 1;
  if (!f_true ()) r |= 2;
  if (f_false () == 1) r |= 4;
  if (f_false () + 0L != 0) r |= 8;
  l = f_sc (); if (l != -16) r |= 16;
  l = f_uc (); if (l != 128) r |= 32;
  l = f_us (); if (l != 65520) r |= 64;
  l = f_ss (); if (l != -16) r |= 128;
  return r == 0 ? 42 : r;
}
#else
int main (void) { return 42; }
#endif
