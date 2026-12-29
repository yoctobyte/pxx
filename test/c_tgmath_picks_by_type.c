/* <tgmath.h> */
#include <stdio.h>
#include <tgmath.h>
#define T(e) _Generic((e), float: "float", double: "double", float _Complex: "float complex", double _Complex: "double complex", default: "other")
int main(void) {
  float f = 2; double d = 2; int i = 2, e; double complex z = 3 + 4 * I;
  printf("%s %s %s %s\n", T(sqrt(f)), T(sqrt(d)), T(sqrt(i)), T(sqrt(z)));
  printf("%s %s %s\n", T(pow(f, f)), T(pow(f, d)), T(pow(f, i)));
  printf("%.7f %.15f %.15f\n", (double)sqrt(f), sqrt(d), sqrt(i));
  printf("%g %g %g\n", fabs(z), creal(sqrt(z)), cimag(sqrt(z)));
  printf("%s %s %g\n", T(fabs(z)), T(fabs(f)), (double)atan2(f, f));
  printf("%s %g %g %ld\n", T(ldexp(f, 3)), (double)ldexp(f, 3), frexp(d, &e), lround(f));
  return 0;
}
