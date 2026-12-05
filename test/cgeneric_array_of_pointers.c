/* _Generic over an ARRAY OF POINTERS, a local, a local static and a global,
   against gcc -std=c11 (expected output). A local array of pointers never had
   its elements' pointee-const recorded (CAllocDeclArray), so it read whatever a
   recycled symbol slot's previous owner left: `int *p[2]` selected
   `const int **` (no association, so `default`) and `char *c[2]`
   `const char **`. f1's `const` pointer locals are there to leave exactly that
   behind for f2.
   bug-c-generic-selection-loses-an-array-elements-pointer-target-and-its-constness */
#include <stdio.h>

#define K(x) _Generic((x), int **: "int **", const int **: "const int **", \
                           char **: "char **", const char **: "const char **", \
                           long **: "long **", int ***: "int ***", \
                           int *: "int *", const int *: "const int *", \
                           int: "int", char *: "char *", default: "default")

int *gp[2];
char *gc[2];

static int f1(void)
{
  const char *a = "x"; const int *b = 0; const char *c2 = a;
  return (b == 0) + (c2 == a);
}

static void f2(void)
{
  int *p[2]; char *c[2]; const char *cc[2]; long *l[2]; int **pp[2];
  const int ci[2] = { 1, 2 };
  static int *sp[2];
  int x = 0; int *pi[2] = { &x, &x };
  printf("p %s\n", K(p));
  printf("p[0] %s\n", K(p[0]));
  printf("*p[0] %s\n", K(*pi[0]));
  printf("&p[0] %s\n", K(&p[0]));
  printf("c %s\n", K(c));
  printf("cc %s\n", K(cc));
  printf("l %s\n", K(l));
  printf("pp %s\n", K(pp));
  printf("ci %s\n", K(ci));
  printf("sp %s\n", K(sp));
  printf("pi %s\n", K(pi));
  printf("gp %s gc %s\n", K(gp), K(gc));
}

int main(void)
{
  printf("f1 %d\n", f1());
  f2();
  return 0;
}
