// SPDX-License-Identifier: Zlib
// `__asm__("name")` labels name the symbol, for variables and functions,
// and `__attribute__((alias))` works on variables as on functions. The
// frontend parsed both and emitted the C++ names. Output compared with g++.
#include <cstdio>

extern int seen __asm__ ("counter");
int counter = 5;

extern "C" int twice (int) __asm__ ("twice_impl");
extern "C" int twice_impl (int x) { return 2 * x; }

int impl = 7;
extern int name __attribute__ ((alias ("impl")));

int main ()
{
  seen += 3;
  name += 1;
  std::printf ("%d %d %d %d\n", counter, twice (21), impl, name);
  return 0;
}
