/* An empty asm template whose output is TIED to a different input
 * expression: afterwards the output holds the input's value.
 *
 *     asm ("" : "=r" (p) : "0" ((void *) (val)));
 *
 * is GRUB's grub_absolute_pointer (include/grub/types.h). pxx accepted it and
 * dropped the copy, so `p` kept whatever its slot held; GRUB i386-pc's serial
 * driver then read the BIOS COM-port table through an uninitialised pointer
 * and the console stayed silent. The `+r` barrier form (x keeps x) must keep
 * working alongside it.
 * bug-c-empty-asm-with-a-matching-input-drops-the-copy
 * Oracle: gcc -O0, same source. */
int printf(const char *, ...);

typedef unsigned long ua;

#define absptr(val) ({ ua __p; asm ("" : "=r" (__p) : "0" ((void *) (val))); (void *) __p; })

static ua g = 5;

int main(void)
{
  ua r, a = 40, b;
  char buf[8] = "abcdefg";
  const char *q = absptr(buf + 2);
  asm ("" : "=r" (r) : "0" (1234UL));
  asm ("" : "=r" (b) : "0" (a + 2));
  asm ("" : "+r" (g));
  asm volatile ("" : "=r" (a), "=r" (r) : "0" (7UL), "1" (g * 3) : "memory");
  printf("%c %lu %lu %lu %lu %lu\n", *q, (ua) absptr(77), b, g, a, r);
  return 0;
}
