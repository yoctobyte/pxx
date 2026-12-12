// A member template named through a qualifier whose template arguments use
// decltype: decltype looks dependent while parsing, so pxx read
// `G<decltype (y)>::inv<3> (4)` as `inv < 3 > (4)`, a comparison, and
// failed with "invalid operands to `<`". A member that is not a template
// still compares.
#include <stdio.h>

template <typename F, typename... R> struct G {
  template <unsigned long I> static int inv (int x) { return x + (int) I + (int) sizeof (F); }
  template <typename T> static int sz () { return (int) sizeof (T); }
  static const int v = 9;
};

int main ()
{
  long y = 0;
  char c = 0;
  printf ("%d %d %d %d %d\n", G<decltype (y)>::inv<3> (4), G<decltype (c), int>::inv<1> (1),
          G<decltype (y)>::sz<decltype (c)> (), G<decltype (c)>::template inv<2> (0),
          G<decltype (y)>::v < 10);
  return 0;
}
