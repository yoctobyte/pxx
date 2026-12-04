/* __builtin_{add,sub,mul}_overflow and _overflow_p on a target without
   __int128 (i386, arm32, riscv32, xtensa): every combination of 8..64-bit,
   signed and unsigned operands and results, at edge values, must report
   overflow and wrap the result exactly as gcc does. pxx expanded them to
   __int128 everywhere, which those targets refuse: 144 files of GRUB 2.14
   i386-pc (safemath.h). Prints a checksum per (op, result type) and a few
   sample lines; gcc -m32 is the oracle. */
#include <stdio.h>
#include <stdint.h>

static const long long sv[] = { 0, 1, -1, 2, -2, 3, 100, -100, 127, -128, 255, 256,
  32767, -32768, 65535, 65536, 2147483647LL, -2147483647LL - 1, 4294967295LL,
  4294967296LL, 3037000499LL, 3037000500LL, -3037000500LL,
  9223372036854775807LL, -9223372036854775807LL - 1 };
static const unsigned long long uv[] = { 0, 1, 2, 3, 127, 128, 255, 256, 65535, 65536,
  2147483647ULL, 2147483648ULL, 4294967295ULL, 4294967296ULL, 4294967297ULL,
  9223372036854775807ULL, 9223372036854775808ULL, 18446744073709551615ULL,
  4294967296ULL * 3 };
#define NS (int)(sizeof sv / sizeof sv[0])
#define NU (int)(sizeof uv / sizeof uv[0])

static unsigned long long h;
static void mix(unsigned long long v) { h = (h ^ v) * 1099511628211ULL; }

#define ALL(OP, RT, AT, BT, AV, NA, BV, NB) \
  for (int i = 0; i < NA; i++) for (int j = 0; j < NB; j++) { \
    AT a = (AT) AV[i]; BT b = (BT) BV[j]; RT r; \
    int o = __builtin_##OP##_overflow(a, b, &r); \
    mix((unsigned long long) o * 3 + 1); mix((unsigned long long)(long long) r); \
    mix((unsigned long long) __builtin_##OP##_overflow_p(a, b, (RT) 0)); }

#define RES(OP, RT) \
  h = 1469598103934665603ULL; \
  ALL(OP, RT, long long, long long, sv, NS, sv, NS) \
  ALL(OP, RT, unsigned long long, unsigned long long, uv, NU, uv, NU) \
  ALL(OP, RT, int, unsigned, sv, NS, uv, NU) \
  ALL(OP, RT, unsigned char, short, uv, NU, sv, NS) \
  ALL(OP, RT, long long, unsigned long long, sv, NS, uv, NU) \
  printf("%s %-20s %016llx\n", #OP, #RT, h);

#define OPS(RT) RES(add, RT) RES(sub, RT) RES(mul, RT)

int main(void) {
  OPS(int8_t) OPS(uint8_t) OPS(int16_t) OPS(uint16_t)
  OPS(int32_t) OPS(uint32_t) OPS(int64_t) OPS(uint64_t)
  { long long r; int o = __builtin_mul_overflow(3037000500LL, 3037000500LL, &r);
    printf("%d %lld\n", o, r); }
  { unsigned r; int o = __builtin_sub_overflow(1u, 2, &r); printf("%d %u\n", o, r); }
  { int r; int o = __builtin_add_overflow(-2147483647 - 1, -1LL, &r); printf("%d %d\n", o, r); }
  { unsigned long long r; int o = __builtin_mul_overflow(-1LL, -1LL, &r); printf("%d %llu\n", o, r); }
  { unsigned long r; int o = __builtin_umull_overflow(65536UL, 65536UL, &r); printf("%d %lu\n", o, r); }
  return 0;
}
