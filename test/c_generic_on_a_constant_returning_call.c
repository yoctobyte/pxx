/* _Generic and typeof of a call to a static function that returns a constant */
#include <stdio.h>
#define T(x) _Generic((x), int: "int", unsigned: "uint", long: "long", unsigned long: "ulong", long long: "ll", unsigned long long: "ull", default: "other")
static long long f(void) { return 1; }
static unsigned long long g(void) { return 1; }
static long h(void) { return 3; }
static unsigned long k(void) { return 3; }
int main(void) {
  __typeof__(f()) a = 1; __typeof__(g()) b = 1;
  printf("%s %s %s %s\n", T(f()), T(g()), T(h()), T(k()));
  printf("%s %s %d\n", T(a), T(b), (int)(f() + g() + h() + k()));
  return 0;
}
