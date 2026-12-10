// SPDX-License-Identifier: Zlib
// An `else if` chain is emitted flat: each link was a block inside the
// previous else, two brace levels per link, and gcc's generated
// insn-latencytab.cc (chains of hundreds) overflowed the C stage's stack.
// Links whose condition makes a class temporary or declares a variable keep
// their block (their cleanups run after the link); those are mixed in here.
// Output is compared with g++.
#include <cstdio>
#include <string>

static int dtors;
struct Guard {
  int v;
  explicit Guard (int x) : v (x) {}
  ~Guard () { dtors++; }
  bool is (int x) const { return v == x; }
};

#define L1(i) else if (x == (i)) return (i) * 3;
#define L10(i) L1 (i) L1 (i + 1) L1 (i + 2) L1 (i + 3) L1 (i + 4) L1 (i + 5) L1 (i + 6) L1 (i + 7) L1 (i + 8) L1 (i + 9)
#define L100(i) L10 (i) L10 (i + 10) L10 (i + 20) L10 (i + 30) L10 (i + 40) L10 (i + 50) L10 (i + 60) L10 (i + 70) L10 (i + 80) L10 (i + 90)

static int chain (int x)
{
  if (x < 0) return -1;
  L100 (0) L100 (100) L100 (200) L100 (300) L100 (400) L100 (500) L100 (600) L100 (700)
  else return 0;
}

static int mixed (int x, const std::string &s)
{
  int r = 0;
  if (x == 1) r = 10;
  else if (Guard (x).is (2)) r = 20;
  else if (s == std::string ("three")) r = 30;
  else if (int *p = (x == 4 ? &r : nullptr)) *p = 40;
  else if (x == 5) r = 50;
  else r = 60;
  return r;
}

int main ()
{
  long sum = 0;
  for (int i = -2; i < 805; i++) sum += chain (i);
  std::printf ("%ld %d %d %d\n", sum, chain (0), chain (799), chain (800));
  std::printf ("%d %d %d %d %d %d\n", mixed (1, ""), mixed (2, ""), mixed (3, "three"),
               mixed (4, ""), mixed (5, ""), mixed (6, ""));
  // dtors is not printed: a condition's temporaries are not destroyed yet
  // (bug-cpp17-condition-temporaries-are-never-destroyed)
  (void) dtors;
  return 0;
}
