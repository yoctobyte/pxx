/* A subscript of a dereferenced pointer CAST steps by the element, as a
   subscript of a dereferenced pointer VARIABLE always did: `(*(T **)e)[i]`.
   It stepped one byte, so the Itanium vtable call
   `((fn)(*(void ***)obj)[2])(obj)` jumped to a pointer built from two
   neighbouring slots. Compared against gcc.
   bug-c-a-subscript-of-a-dereferenced-pointer-cast-steps-bytes */
#include <stdio.h>

typedef long (*fn)(long);
static long f0(long x) { return x + 100; }
static long f1(long x) { return x + 200; }
static long f2(long x) { return x + 300; }
static void *tbl[3] = { (void *)f0, (void *)f1, (void *)f2 };
static long ltbl[3] = { 7, 8, 9 };
struct pt { int x, y; };
static struct pt pts[3] = { { 1, 2 }, { 3, 4 }, { 5, 6 } };

int main(void)
{
  void **obj[1] = { tbl };
  long *lobj[1] = { ltbl };
  struct pt *pobj[1] = { pts };
  void *e = obj, *le = lobj, *pe = pobj;
  void **pp;

  printf("call %ld %ld\n", ((fn)(*(void ***)e)[2])(1), ((fn)(*(void ***)e)[0])(1));
  printf("void* %d %d\n", (*(void ***)e)[1] == (void *)f1, (*(char ***)e)[2] == (char *)f2);
  printf("long %ld %ld\n", (*(long **)le)[2], (*(long **)le)[0]);
  printf("struct %d %d\n", (*(struct pt **)pe)[2].y, (*(struct pt **)pe)[1].x);
  pp = &(*(void ***)e)[1];
  printf("addr %d %d\n", *pp == (void *)f1, *((*(void ***)e) + 2) == (void *)f2);
  return 0;
}
