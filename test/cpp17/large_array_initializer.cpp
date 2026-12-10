// SPDX-License-Identifier: Zlib
// A large braced initializer: 20000 elements, built by macros so the file
// stays small. The C emitter appended each element with `s := s + e`, copying
// the whole list every time and keeping the copies: 8000 elements took 756 MB,
// 20000 more than 4 GB, and libcpp's 218382-byte uname2c_tree took a session
// down at 75 GB. Output is compared with g++.
#include <cstdio>

#define E10(x) x, x + 1, x + 2, x + 3, x + 4, x + 5, x + 6, x + 7, x + 8, x + 9
#define E100(x) E10 (x), E10 (x + 10), E10 (x + 20), E10 (x + 30), E10 (x + 40), \
  E10 (x + 50), E10 (x + 60), E10 (x + 70), E10 (x + 80), E10 (x + 90)
#define E1000(x) E100 (x), E100 (x + 1), E100 (x + 2), E100 (x + 3), E100 (x + 4), \
  E100 (x + 5), E100 (x + 6), E100 (x + 7), E100 (x + 8), E100 (x + 9)
#define E10000(x) E1000 (x), E1000 (x + 3), E1000 (x + 5), E1000 (x + 7), E1000 (x + 11), \
  E1000 (x + 13), E1000 (x + 17), E1000 (x + 19), E1000 (x + 23), E1000 (x + 29)

static const unsigned char tab[] = { E10000 (0), E10000 (31) };

int main () {
  unsigned long sum = 0;
  for (unsigned i = 0; i < sizeof tab; i++) sum = sum * 31 + tab[i];
  printf ("%zu %lu %d %d\n", sizeof tab, sum, tab[0], tab[19999]);
  return 0;
}
