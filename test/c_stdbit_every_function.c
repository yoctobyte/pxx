#include <stdio.h>
#include <stdbit.h>
/* every function of <stdbit.h>, by name and by the type-generic macro */
static const unsigned long long v[] = { 0, 1, 2, 3, 5, 64, 127, 128, 200, 255, 256, 32767, 32768, 65535, 65536, 0x7fffffff, 0x80000000, 0xffffffff, 0x100000000, 0x123456789abcdef0, 0x8000000000000000, 0xfffffffffffffffe, 0xffffffffffffffff };
#define T(t, s) static void t_##s(void) { for (unsigned i = 0; i < sizeof v / sizeof *v; i++) { t x = (t)v[i]; printf(#s " %llx:", (unsigned long long)x); \
  printf(" %llx", (unsigned long long)stdc_leading_zeros_##s(x)); if (stdc_leading_zeros(x) != stdc_leading_zeros_##s(x)) printf("!"); \
  printf(" %llx", (unsigned long long)stdc_leading_ones_##s(x)); if (stdc_leading_ones(x) != stdc_leading_ones_##s(x)) printf("!"); \
  printf(" %llx", (unsigned long long)stdc_trailing_zeros_##s(x)); if (stdc_trailing_zeros(x) != stdc_trailing_zeros_##s(x)) printf("!"); \
  printf(" %llx", (unsigned long long)stdc_trailing_ones_##s(x)); if (stdc_trailing_ones(x) != stdc_trailing_ones_##s(x)) printf("!"); \
  printf(" %llx", (unsigned long long)stdc_first_leading_zero_##s(x)); if (stdc_first_leading_zero(x) != stdc_first_leading_zero_##s(x)) printf("!"); \
  printf(" %llx", (unsigned long long)stdc_first_leading_one_##s(x)); if (stdc_first_leading_one(x) != stdc_first_leading_one_##s(x)) printf("!"); \
  printf(" %llx", (unsigned long long)stdc_first_trailing_zero_##s(x)); if (stdc_first_trailing_zero(x) != stdc_first_trailing_zero_##s(x)) printf("!"); \
  printf(" %llx", (unsigned long long)stdc_first_trailing_one_##s(x)); if (stdc_first_trailing_one(x) != stdc_first_trailing_one_##s(x)) printf("!"); \
  printf(" %llx", (unsigned long long)stdc_count_zeros_##s(x)); if (stdc_count_zeros(x) != stdc_count_zeros_##s(x)) printf("!"); \
  printf(" %llx", (unsigned long long)stdc_count_ones_##s(x)); if (stdc_count_ones(x) != stdc_count_ones_##s(x)) printf("!"); \
  printf(" %llx", (unsigned long long)stdc_has_single_bit_##s(x)); if (stdc_has_single_bit(x) != stdc_has_single_bit_##s(x)) printf("!"); \
  printf(" %llx", (unsigned long long)stdc_bit_width_##s(x)); if (stdc_bit_width(x) != stdc_bit_width_##s(x)) printf("!"); \
  printf(" %llx", (unsigned long long)stdc_bit_floor_##s(x)); if (stdc_bit_floor(x) != stdc_bit_floor_##s(x)) printf("!"); \
  printf(" %llx", (unsigned long long)stdc_bit_ceil_##s(x)); if (stdc_bit_ceil(x) != stdc_bit_ceil_##s(x)) printf("!"); \
  puts(""); } }
T(unsigned char, uc) T(unsigned short, us) T(unsigned int, ui) T(unsigned long long, ull)
int main(void) { t_uc(); t_us(); t_ui(); t_ull(); printf("%zu %zu %d %d\n", sizeof stdc_bit_floor((unsigned char)1), sizeof stdc_count_ones(1ull), stdc_bit_width(5ul), __STDC_ENDIAN_NATIVE__ == __STDC_ENDIAN_LITTLE__); return 0; }
