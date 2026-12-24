/* A function gets a realigned frame only for a LOCAL of an over-aligned
   type: using a global whose variable shares its struct tag's name
   (Rainyday's `struct kpti_tables kpti_tables`), a pointer to such a struct,
   or sizeof of it must leave the stack alone -- a 4 KB realigned frame ran
   an AP off its boot stack. A real aligned local still gets its alignment. */
#include <stdio.h>
#include <stdint.h>
struct big { char b[64]; } __attribute__((aligned(4096)));
struct big big;
typedef struct big big_t;
static uintptr_t sp_of(void) { char c; return (uintptr_t)&c; }
static uintptr_t uses_global(int i) { big.b[i] = 1; return sp_of(); }
static uintptr_t uses_pointer(struct big *p) { p->b[1] = 2; return sp_of() + sizeof(struct big) * 0; }
static uintptr_t uses_typedef_ptr(big_t *p) { p->b[2] = 3; return sp_of(); }
static int has_local(void) { struct big l; l.b[0] = 5; return (int)(((uintptr_t)&l & 4095) == 0) + l.b[0]; }
static uintptr_t plain(void) { return sp_of(); }
int main(void) {
  uintptr_t p0 = plain(), p1 = uses_global(3), p2 = uses_pointer(&big), p3 = uses_typedef_ptr(&big);
  long d1 = (long)(p0 - p1), d2 = (long)(p0 - p2), d3 = (long)(p0 - p3);
  printf("no realign: %d %d %d\n", d1 > -256 && d1 < 256, d2 > -256 && d2 < 256, d3 > -256 && d3 < 256);
  printf("local aligned: %d\n", has_local());
  return 0;
}
