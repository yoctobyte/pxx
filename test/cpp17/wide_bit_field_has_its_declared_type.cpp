// A bit-field wider than int has its declared type in arithmetic:
// uint64_t m_val : 61 times a constant wraps modulo 2^64, not 2^61. pxx
// emits C, where (in gcc and pxx) such a field keeps its own width: gcc's
// profile_count::probability_in (m_val * max_probability / overall)
// differed for counts above ~2^34, and pxx-built cc1 chose other
// registers at -O2 (libiberty splay-tree.c rbp vs rbx).
#include <cstdio>
#include <cstdint>
struct pc { uint64_t m_val : 61; unsigned q : 3; };
struct pp { uint32_t m_val : 29; unsigned q : 3; };
static volatile uint64_t big = 123456789012ull;
int main () { pc a; a.m_val = big; a.q = 1; pp b; b.m_val = (1u << 28) + 5; b.q = 2;
  uint64_t r1 = a.m_val * (uint32_t) 134217728u; uint64_t r2 = (a.m_val << 4) >> 4; uint64_t r3 = a.m_val * a.m_val; uint64_t r4 = b.m_val * 16u; auto r5 = a.m_val + 0;
  a.m_val = a.m_val * 3u; a.m_val += 5; a.m_val++; ++a.m_val; a.m_val <<= 1; uint64_t r6 = a.m_val; a.m_val = (1ull << 61) - 1; a.m_val += 2; uint64_t r7 = a.m_val;
  std::printf ("%llu %llu %d ", (unsigned long long) r6, (unsigned long long) r7, (int) a.q);
  std::printf ("%llu %llu %llu %llu %d\n", (unsigned long long) r1, (unsigned long long) r2, (unsigned long long) r3, (unsigned long long) r4, (int) sizeof (r5)); return 0; }
