/* typeof of an ARRAY object is the array type (gcc), not its element.
   pxx took the element: `typeof(ia) x = {..}` declared a scalar and the
   initializer wrote past it (SIGSEGV), and __builtin_types_compatible_p
   compared an array of pointers equal to a pointer, so systemd's ELEMENTSOF
   chose its void arm and a _Static_assert over it failed. */
#include <stdio.h>
#include <errno.h>
#define VOID_0 ((void)0)
#define ELEMENTSOF(x) (__builtin_choose_expr(!__builtin_types_compatible_p(typeof(x), typeof(&*(x))), sizeof(x)/sizeof((x)[0]), VOID_0))
#define __same_type(a, b) __builtin_types_compatible_p(typeof(a), typeof(b))
typedef enum F { FA = 1 << 0, FB = 1 << 1, FC = 1 << 2, _FINV = -EINVAL, _FALL = (1 << 3) - 1 } F;
static const char *const strs[] = { "a", "b", "c" };
_Static_assert((1 << ELEMENTSOF(strs)) - 1 == _FALL, "ELEMENTSOF of an array of pointers");
static int ia[4] = {1, 2, 3, 4};
static double m2[3][2];
struct P { int x, y; };
static struct P ps[2] = {{1, 2}, {3, 4}};
struct S { int m[3][2]; char tag[5]; } s;
typedef int A4[4];
int main(void) {
  typeof(ia) x = {5, 6, 7, 8};
  typeof(strs) y = {"p", "q", "r"};
  __typeof__(s.m) z;
  typeof(s.tag) t = "abcd";
  typeof(m2) w;
  typeof(ps) q = {{9, 8}, {7, 6}};
  A4 *pa = &x;
  printf("%d %d %d %d %d %d\n", (int)sizeof x, (int)sizeof y, (int)sizeof z, (int)sizeof t, (int)sizeof w, (int)sizeof q);
  printf("%d %s %s %d %d\n", x[3], y[2], t, q[1].x, (*pa)[2]);
  printf("%d %d %d %d %d %d %d\n",
    __builtin_types_compatible_p(typeof(strs), typeof(&*(strs))),
    __builtin_types_compatible_p(typeof(ia), typeof(&*(ia))),
    __builtin_types_compatible_p(typeof(ia), int *),
    __builtin_types_compatible_p(typeof(ia), int[4]),
    __builtin_types_compatible_p(typeof(ia), A4),
    __builtin_types_compatible_p(typeof(&ia), A4 *),
    __builtin_types_compatible_p(typeof(&*(ia)), int *));
  printf("%d %d %d %d\n", __same_type(ps, &ps[0]), __same_type(s.m, s.m), (int)ELEMENTSOF(ia), (int)ELEMENTSOF(s.tag));
  (void)z; (void)w;
  return 0;
}
