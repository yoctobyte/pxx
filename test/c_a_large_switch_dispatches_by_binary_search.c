/* A switch with many cases dispatches by binary search over the sorted case
   values (it was a linear compare chain: case 399 of 400 ran 400 compares).
   Every shape the dispatch must keep: dense and sparse values, negative
   values, GNU `case LO ... HI:`, an unsigned selector with a value past
   INT_MAX, default and no default, fallthrough, a nested switch, Duff's
   device. perf-c-a-dense-switch-is-a-linear-compare-chain */
#include <stdio.h>

static int dense (int x) {
  switch (x) {
#define C(n) case n: return n * 3 + 1;
#define C10(n) C(n##0) C(n##1) C(n##2) C(n##3) C(n##4) C(n##5) C(n##6) C(n##7) C(n##8) C(n##9)
    C10(1) C10(2) C10(3) C10(4) C10(5) C10(6) C10(7) C10(8) C10(9)
    case 0: return -7;
    case 1: return -8;
    case 2: return -9;
    default: return -1;
  }
}

static int sparse (long x) {
  switch (x) {
    case -1000000: return 1;
    case -77: return 2;
    case -1: return 3;
    case 0: return 4;
    case 5 ... 9: return 5;
    case 31: return 6;
    case 1000: return 7;
    case 65536: return 8;
    case 2147483647L: return 9;
    case 4000000000L: return 10;
    case 12 ... 20: return 11;
  }
  return 0;
}

static int uns (unsigned u) {
  switch (u) {
    case 0u: return 1;
    case 1u: return 2;
    case 7u: return 3;
    case 100u: return 4;
    case 0x7fffffffu: return 5;
    case 0x80000000u: return 6;
    case 0xfffffffeu: return 7;
    case 0xffffffffu: return 8;
  }
  return 0;
}

static int fall (int x) {
  int r = 0;
  switch (x) {
    case 1: r += 1;
    case 2: r += 10;
    case 3: r += 100; break;
    case 4: r += 1000;
    case 5: case 6: case 7: case 8: r += 5; break;
    default: r = -x;
    case 9: r += 2;
  }
  return r;
}

static int nested (int a, int b) {
  switch (a) {
    case 1: case 2: case 3: case 4: case 5:
      switch (b) {
        case 10: case 20: case 30: case 40: case 50: case 60: return a * 100 + b;
        default: return a;
      }
    case 6: return 6;
    default: return -a;
  }
}

static int duff (int n) {
  int c = 0, k = (n + 7) / 8;
  if (n <= 0) return 0;
  switch (n % 8) {
    case 0: do { c++;
    case 7: c++;
    case 6: c++;
    case 5: c++;
    case 4: c++;
    case 3: c++;
    case 2: c++;
    case 1: c++;
            } while (--k > 0);
  }
  return c;
}

int main (void) {
  long s = 0;
  int i;
  for (i = -3; i < 105; i++) s = s * 31 + dense (i);
  printf ("dense %ld %d %d %d\n", s, dense (0), dense (99), dense (100));
  long sv[] = {-1000001, -1000000, -77, -2, -1, 0, 4, 5, 7, 9, 10, 12, 20, 21, 31, 1000, 65536, 2147483647L, 4000000000L, 3};
  for (i = 0; i < 20; i++) printf ("%d ", sparse (sv[i]));
  printf ("\n");
  unsigned uv[] = {0u, 1u, 2u, 7u, 100u, 0x7fffffffu, 0x80000000u, 0x80000001u, 0xfffffffeu, 0xffffffffu};
  for (i = 0; i < 10; i++) printf ("%d ", uns (uv[i]));
  printf ("\n");
  for (i = 0; i < 11; i++) printf ("%d ", fall (i));
  printf ("\n%d %d %d %d %d\n", nested (3, 40), nested (3, 41), nested (6, 1), nested (9, 1), nested (5, 60));
  for (i = 0; i < 20; i++) printf ("%d ", duff (i));
  printf ("\n");
  return 0;
}
