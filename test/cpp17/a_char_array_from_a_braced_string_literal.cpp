// [dcl.init.string]: `char s[] {"lit"}` and `char s[] = {"lit"}` initialize
// from the literal, the braces optional. pxx took the list as one element:
// sizeof s was 1 and s held the literal's address (nlohmann json's
// unit-constructor1 "char[]": the string's bytes were garbage, type_error.316).
#include <cstdio>

const char g1[] {"global"};
char g2[] = {"g2"};
struct M { char name[8]; int n; };
M m {{"mem"}, 3};

int main () {
  const char s[] {"Hello world"};
  char t[] {"ab"};
  const char u[] = {"xyz"};
  char v[8] {"hi"};
  static const char w[] {"static"};
  const char *x[] {"p", "q"};
  char y[2][4] {{"ab"}, {"cd"}};
  std::printf ("%zu [%s] %zu [%s] %zu [%s] %zu [%s] %zu [%s]\n", sizeof s, s, sizeof t, t, sizeof u, u, sizeof v, v, sizeof w, w);
  std::printf ("%zu [%s] %zu [%s] [%s] %d %zu [%s%s] [%s %s]\n", sizeof g1, g1, sizeof g2, g2, m.name, m.n, sizeof x, x[0], x[1], y[0], y[1]);
  t[0] = 'A';
  std::printf ("[%s] %d\n", t, (int) v[7]);
  return 0;
}
