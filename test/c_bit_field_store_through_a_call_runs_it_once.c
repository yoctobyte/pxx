/* A bit-field store is a read-modify-write of its storage unit. Through a
   call (gcc's cfgexpand `TREE_ADDRESSABLE (marked_parms.pop ()) = 0`) the
   call must run once, not once for the load and again for the store. */
#include <stdio.h>
struct B { unsigned a : 1; unsigned b : 1; unsigned c : 30; };
static struct B arr[8];
static int n = 8, calls;
static struct B *pop (void) { calls++; return &arr[--n]; }
int main (void)
{
  int i;
  unsigned v;
  for (i = 0; i < 8; i++) { arr[i].a = arr[i].b = 1; arr[i].c = 10 * i; }
  pop ()->a = 0;
  pop ()->b = 0;
  pop ()->c += 3;
  pop ()->c++;
  ++pop ()->c;
  v = (pop ()->c = 77);
  pop ()->c -= 1;
  printf ("calls=%d n=%d v=%u\n", calls, n, v);
  for (i = 0; i < 8; i++) printf ("%u%u:%u ", arr[i].a, arr[i].b, arr[i].c);
  printf ("\n");
  return 0;
}
