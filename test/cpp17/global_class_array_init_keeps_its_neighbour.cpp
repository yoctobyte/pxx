// A global array of a class with a constructor is built in a local and
// copied in at startup. The copy was sized by the local, and the C stage
// sized that local from the commas INSIDE its parenthesised elements, so
// `(ctor (&t, (v = 1, &v)), t)` counted as four elements. The copy into
// `lower` then overran it into `upper`, which sits behind it (declaration
// order) but was initialised first (definition order) - exactly gcc's
// mode_size and mode_precision in insn-modes.cc. pxx-built cc1 then had no
// integer modes and failed every input.
#include <cstdio>

struct poly
{
  unsigned short coeffs[1];
  poly (const int &c) : coeffs { (unsigned short) c } { }
};

extern poly lower[5];
extern poly upper[5];
poly upper[5] = { 6, 7, 8, 9, 10 };
poly lower[5] = { 1, 2, 3, 4, 5 };

int main ()
{
  int sum = 0;
  for (int i = 0; i < 5; i++)
    sum = sum * 3 + lower[i].coeffs[0] + upper[i].coeffs[0] * 7;
  std::printf ("%d %d %d %d %d\n", (int) sizeof lower, lower[4].coeffs[0], upper[0].coeffs[0], upper[4].coeffs[0], sum);
  return 0;
}
