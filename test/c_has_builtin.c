/* __has_builtin answers 1 exactly for the builtins pxx implements, and each of
   them works when called. Every name in cpreproc.inc's CPHasBuiltinNames is
   asked here and called; the output matches gcc's.
   feature-cpp17-libstdcxx-15-header-census */
#include <stdio.h>
#include <stdarg.h>
#include <stddef.h>

#ifndef __has_builtin
#error "__has_builtin is not defined"
#endif

/* asked in #if, where __has_builtin is defined to work (gcc also takes it
   in ordinary text; that is an extension pxx does not copy) */
static const char answers[] =
#if __has_builtin(__builtin_abort)
  "__builtin_abort 1\n"
#else
  "__builtin_abort 0\n"
#endif
#if __has_builtin(__builtin_abs)
  "__builtin_abs 1\n"
#else
  "__builtin_abs 0\n"
#endif
#if __has_builtin(__builtin_add_overflow)
  "__builtin_add_overflow 1\n"
#else
  "__builtin_add_overflow 0\n"
#endif
#if __has_builtin(__builtin_alloca)
  "__builtin_alloca 1\n"
#else
  "__builtin_alloca 0\n"
#endif
#if __has_builtin(__builtin_assume_aligned)
  "__builtin_assume_aligned 1\n"
#else
  "__builtin_assume_aligned 0\n"
#endif
#if __has_builtin(__builtin_bswap16)
  "__builtin_bswap16 1\n"
#else
  "__builtin_bswap16 0\n"
#endif
#if __has_builtin(__builtin_bswap32)
  "__builtin_bswap32 1\n"
#else
  "__builtin_bswap32 0\n"
#endif
#if __has_builtin(__builtin_bswap64)
  "__builtin_bswap64 1\n"
#else
  "__builtin_bswap64 0\n"
#endif
#if __has_builtin(__builtin_calloc)
  "__builtin_calloc 1\n"
#else
  "__builtin_calloc 0\n"
#endif
#if __has_builtin(__builtin_choose_expr)
  "__builtin_choose_expr 1\n"
#else
  "__builtin_choose_expr 0\n"
#endif
#if __has_builtin(__builtin_clz)
  "__builtin_clz 1\n"
#else
  "__builtin_clz 0\n"
#endif
#if __has_builtin(__builtin_clzl)
  "__builtin_clzl 1\n"
#else
  "__builtin_clzl 0\n"
#endif
#if __has_builtin(__builtin_clzll)
  "__builtin_clzll 1\n"
#else
  "__builtin_clzll 0\n"
#endif
#if __has_builtin(__builtin_constant_p)
  "__builtin_constant_p 1\n"
#else
  "__builtin_constant_p 0\n"
#endif
#if __has_builtin(__builtin_ctz)
  "__builtin_ctz 1\n"
#else
  "__builtin_ctz 0\n"
#endif
#if __has_builtin(__builtin_ctzl)
  "__builtin_ctzl 1\n"
#else
  "__builtin_ctzl 0\n"
#endif
#if __has_builtin(__builtin_ctzll)
  "__builtin_ctzll 1\n"
#else
  "__builtin_ctzll 0\n"
#endif
#if __has_builtin(__builtin_dynamic_object_size)
  "__builtin_dynamic_object_size 1\n"
#else
  "__builtin_dynamic_object_size 0\n"
#endif
#if __has_builtin(__builtin_exit)
  "__builtin_exit 1\n"
#else
  "__builtin_exit 0\n"
#endif
#if __has_builtin(__builtin_expect)
  "__builtin_expect 1\n"
#else
  "__builtin_expect 0\n"
#endif
#if __has_builtin(__builtin_ffs)
  "__builtin_ffs 1\n"
#else
  "__builtin_ffs 0\n"
#endif
#if __has_builtin(__builtin_ffsl)
  "__builtin_ffsl 1\n"
#else
  "__builtin_ffsl 0\n"
#endif
#if __has_builtin(__builtin_ffsll)
  "__builtin_ffsll 1\n"
#else
  "__builtin_ffsll 0\n"
#endif
#if __has_builtin(__builtin_frame_address)
  "__builtin_frame_address 1\n"
#else
  "__builtin_frame_address 0\n"
#endif
#if __has_builtin(__builtin_free)
  "__builtin_free 1\n"
#else
  "__builtin_free 0\n"
#endif
#if __has_builtin(__builtin_ia32_pause)
  "__builtin_ia32_pause 1\n"
#else
  "__builtin_ia32_pause 0\n"
#endif
#if __has_builtin(__builtin_imaxabs)
  "__builtin_imaxabs 1\n"
#else
  "__builtin_imaxabs 0\n"
#endif
#if __has_builtin(__builtin_inf)
  "__builtin_inf 1\n"
#else
  "__builtin_inf 0\n"
#endif
#if __has_builtin(__builtin_isnan)
  "__builtin_isnan 1\n"
#else
  "__builtin_isnan 0\n"
#endif
#if __has_builtin(__builtin_labs)
  "__builtin_labs 1\n"
#else
  "__builtin_labs 0\n"
#endif
#if __has_builtin(__builtin_llabs)
  "__builtin_llabs 1\n"
#else
  "__builtin_llabs 0\n"
#endif
#if __has_builtin(__builtin_malloc)
  "__builtin_malloc 1\n"
#else
  "__builtin_malloc 0\n"
#endif
#if __has_builtin(__builtin_memcmp)
  "__builtin_memcmp 1\n"
#else
  "__builtin_memcmp 0\n"
#endif
#if __has_builtin(__builtin_memcpy)
  "__builtin_memcpy 1\n"
#else
  "__builtin_memcpy 0\n"
#endif
#if __has_builtin(__builtin_memmove)
  "__builtin_memmove 1\n"
#else
  "__builtin_memmove 0\n"
#endif
#if __has_builtin(__builtin_memset)
  "__builtin_memset 1\n"
#else
  "__builtin_memset 0\n"
#endif
#if __has_builtin(__builtin_mul_overflow)
  "__builtin_mul_overflow 1\n"
#else
  "__builtin_mul_overflow 0\n"
#endif
#if __has_builtin(__builtin_object_size)
  "__builtin_object_size 1\n"
#else
  "__builtin_object_size 0\n"
#endif
#if __has_builtin(__builtin_offsetof)
  "__builtin_offsetof 1\n"
#else
  "__builtin_offsetof 0\n"
#endif
#if __has_builtin(__builtin_parity)
  "__builtin_parity 1\n"
#else
  "__builtin_parity 0\n"
#endif
#if __has_builtin(__builtin_parityl)
  "__builtin_parityl 1\n"
#else
  "__builtin_parityl 0\n"
#endif
#if __has_builtin(__builtin_parityll)
  "__builtin_parityll 1\n"
#else
  "__builtin_parityll 0\n"
#endif
#if __has_builtin(__builtin_popcount)
  "__builtin_popcount 1\n"
#else
  "__builtin_popcount 0\n"
#endif
#if __has_builtin(__builtin_popcountl)
  "__builtin_popcountl 1\n"
#else
  "__builtin_popcountl 0\n"
#endif
#if __has_builtin(__builtin_popcountll)
  "__builtin_popcountll 1\n"
#else
  "__builtin_popcountll 0\n"
#endif
#if __has_builtin(__builtin_prefetch)
  "__builtin_prefetch 1\n"
#else
  "__builtin_prefetch 0\n"
#endif
#if __has_builtin(__builtin_return_address)
  "__builtin_return_address 1\n"
#else
  "__builtin_return_address 0\n"
#endif
#if __has_builtin(__builtin_sadd_overflow)
  "__builtin_sadd_overflow 1\n"
#else
  "__builtin_sadd_overflow 0\n"
#endif
#if __has_builtin(__builtin_saddl_overflow)
  "__builtin_saddl_overflow 1\n"
#else
  "__builtin_saddl_overflow 0\n"
#endif
#if __has_builtin(__builtin_saddll_overflow)
  "__builtin_saddll_overflow 1\n"
#else
  "__builtin_saddll_overflow 0\n"
#endif
#if __has_builtin(__builtin_smul_overflow)
  "__builtin_smul_overflow 1\n"
#else
  "__builtin_smul_overflow 0\n"
#endif
#if __has_builtin(__builtin_smull_overflow)
  "__builtin_smull_overflow 1\n"
#else
  "__builtin_smull_overflow 0\n"
#endif
#if __has_builtin(__builtin_smulll_overflow)
  "__builtin_smulll_overflow 1\n"
#else
  "__builtin_smulll_overflow 0\n"
#endif
#if __has_builtin(__builtin_ssub_overflow)
  "__builtin_ssub_overflow 1\n"
#else
  "__builtin_ssub_overflow 0\n"
#endif
#if __has_builtin(__builtin_ssubl_overflow)
  "__builtin_ssubl_overflow 1\n"
#else
  "__builtin_ssubl_overflow 0\n"
#endif
#if __has_builtin(__builtin_ssubll_overflow)
  "__builtin_ssubll_overflow 1\n"
#else
  "__builtin_ssubll_overflow 0\n"
#endif
#if __has_builtin(__builtin_strcat)
  "__builtin_strcat 1\n"
#else
  "__builtin_strcat 0\n"
#endif
#if __has_builtin(__builtin_strchr)
  "__builtin_strchr 1\n"
#else
  "__builtin_strchr 0\n"
#endif
#if __has_builtin(__builtin_strcmp)
  "__builtin_strcmp 1\n"
#else
  "__builtin_strcmp 0\n"
#endif
#if __has_builtin(__builtin_strcpy)
  "__builtin_strcpy 1\n"
#else
  "__builtin_strcpy 0\n"
#endif
#if __has_builtin(__builtin_strlen)
  "__builtin_strlen 1\n"
#else
  "__builtin_strlen 0\n"
#endif
#if __has_builtin(__builtin_strncmp)
  "__builtin_strncmp 1\n"
#else
  "__builtin_strncmp 0\n"
#endif
#if __has_builtin(__builtin_strncpy)
  "__builtin_strncpy 1\n"
#else
  "__builtin_strncpy 0\n"
#endif
#if __has_builtin(__builtin_strrchr)
  "__builtin_strrchr 1\n"
#else
  "__builtin_strrchr 0\n"
#endif
#if __has_builtin(__builtin_sub_overflow)
  "__builtin_sub_overflow 1\n"
#else
  "__builtin_sub_overflow 0\n"
#endif
#if __has_builtin(__builtin_types_compatible_p)
  "__builtin_types_compatible_p 1\n"
#else
  "__builtin_types_compatible_p 0\n"
#endif
#if __has_builtin(__builtin_uadd_overflow)
  "__builtin_uadd_overflow 1\n"
#else
  "__builtin_uadd_overflow 0\n"
#endif
#if __has_builtin(__builtin_uaddl_overflow)
  "__builtin_uaddl_overflow 1\n"
#else
  "__builtin_uaddl_overflow 0\n"
#endif
#if __has_builtin(__builtin_uaddll_overflow)
  "__builtin_uaddll_overflow 1\n"
#else
  "__builtin_uaddll_overflow 0\n"
#endif
#if __has_builtin(__builtin_umul_overflow)
  "__builtin_umul_overflow 1\n"
#else
  "__builtin_umul_overflow 0\n"
#endif
#if __has_builtin(__builtin_umull_overflow)
  "__builtin_umull_overflow 1\n"
#else
  "__builtin_umull_overflow 0\n"
#endif
#if __has_builtin(__builtin_umulll_overflow)
  "__builtin_umulll_overflow 1\n"
#else
  "__builtin_umulll_overflow 0\n"
#endif
#if __has_builtin(__builtin_unreachable)
  "__builtin_unreachable 1\n"
#else
  "__builtin_unreachable 0\n"
#endif
#if __has_builtin(__builtin_usub_overflow)
  "__builtin_usub_overflow 1\n"
#else
  "__builtin_usub_overflow 0\n"
#endif
#if __has_builtin(__builtin_usubl_overflow)
  "__builtin_usubl_overflow 1\n"
#else
  "__builtin_usubl_overflow 0\n"
#endif
#if __has_builtin(__builtin_usubll_overflow)
  "__builtin_usubll_overflow 1\n"
#else
  "__builtin_usubll_overflow 0\n"
#endif
#if __has_builtin(__builtin_va_arg)
  "__builtin_va_arg 1\n"
#else
  "__builtin_va_arg 0\n"
#endif
#if __has_builtin(__builtin_va_copy)
  "__builtin_va_copy 1\n"
#else
  "__builtin_va_copy 0\n"
#endif
#if __has_builtin(__builtin_va_end)
  "__builtin_va_end 1\n"
#else
  "__builtin_va_end 0\n"
#endif
#if __has_builtin(__builtin_va_start)
  "__builtin_va_start 1\n"
#else
  "__builtin_va_start 0\n"
#endif
#if __has_builtin(__builtin_va_list)
  "__builtin_va_list 1\n"
#else
  "__builtin_va_list 0\n"
#endif
#if __has_builtin(__builtin_no_such_thing)
  "__builtin_no_such_thing 1\n"
#else
  "__builtin_no_such_thing 0\n"
#endif
#if __has_builtin(printf)
  "printf 1\n"
#else
  "printf 0\n"
#endif
  ;

struct S { char c; int i; };

static int sum(int n, ...)
{
  va_list ap, aq;
  int s = 0, k;
  __builtin_va_start(ap, n);
  __builtin_va_copy(aq, ap);
  for (k = 0; k < n; k++) s += __builtin_va_arg(aq, int);
  __builtin_va_end(aq);
  __builtin_va_end(ap);
  return s;
}

int main(void)
{
  char a[16] = "hello", b[16] = "help";
  int r = 0, *p;
  unsigned u = 0;
  long l = 0;
  long long ll = 0;
  unsigned long ul = 0;
  unsigned long long ull = 0;
  void *m;

  fputs(answers, stdout);

  /* and each works */
  printf("abs %d %ld %lld %lld\n", __builtin_abs(-3), __builtin_labs(-4L),
         __builtin_llabs(-5LL), (long long)__builtin_imaxabs(-6));
  printf("ovf %d", __builtin_add_overflow(2147483647, 1, &r)); printf(" %d", r);
  printf(" %d", __builtin_sub_overflow(1, 2, &u)); printf(" %u", u);
  printf(" %d\n", __builtin_mul_overflow(65536, 65536, &r));
  printf("sovf %d %d %d", __builtin_sadd_overflow(1, 2, &r), __builtin_saddl_overflow(1L, 2L, &l),
         __builtin_saddll_overflow(1LL, 2LL, &ll));
  printf(" %d %d %d", __builtin_ssub_overflow(1, 2, &r), __builtin_ssubl_overflow(1L, 2L, &l),
         __builtin_ssubll_overflow(1LL, 2LL, &ll));
  printf(" %d %d %d\n", __builtin_smul_overflow(3, 4, &r), __builtin_smull_overflow(3L, 4L, &l),
         __builtin_smulll_overflow(3LL, 4LL, &ll));
  printf("uovf %d %d %d", __builtin_uadd_overflow(4294967295u, 1u, &u),
         __builtin_uaddl_overflow(1ul, 2ul, &ul), __builtin_uaddll_overflow(1ull, 2ull, &ull));
  printf(" %d %d %d", __builtin_usub_overflow(1u, 2u, &u), __builtin_usubl_overflow(1ul, 2ul, &ul),
         __builtin_usubll_overflow(1ull, 2ull, &ull));
  printf(" %d %d %d\n", __builtin_umul_overflow(3u, 4u, &u), __builtin_umull_overflow(3ul, 4ul, &ul),
         __builtin_umulll_overflow(3ull, 4ull, &ull));
  printf("bswap %x %x %llx\n", __builtin_bswap16(0x1234), __builtin_bswap32(0x12345678u),
         (unsigned long long)__builtin_bswap64(0x0102030405060708ull));
  printf("bits %d %d %d %d %d %d\n", __builtin_clz(1u), __builtin_clzl(1ul), __builtin_clzll(1ull),
         __builtin_ctz(8u), __builtin_ctzl(16ul), __builtin_ctzll(32ull));
  printf("bits2 %d %d %d %d %d %d\n", __builtin_ffs(8), __builtin_ffsl(16L), __builtin_ffsll(0LL),
         __builtin_popcount(7u), __builtin_popcountl(15ul), __builtin_popcountll(31ull));
  printf("parity %d %d %d\n", __builtin_parity(7u), __builtin_parityl(3ul), __builtin_parityll(1ull));
  printf("misc %d %d %d %d\n", __builtin_constant_p(r), (int)__builtin_expect(5, 5),
         __builtin_choose_expr(1, 10, 20), __builtin_types_compatible_p(int, int));
  printf("offsetof %d\n", (int)__builtin_offsetof(struct S, i));
  printf("inf %d nan %d\n", __builtin_inf() > 1e308, __builtin_isnan(0.0));
  printf("str %d %d %d %d\n", (int)__builtin_strlen(a), __builtin_strcmp(a, b) > 0,
         __builtin_strncmp(a, b, 3), __builtin_memcmp(a, b, 3));
  printf("strchr %s %s\n", __builtin_strchr(a, 'l'), __builtin_strrchr(a, 'l'));
  __builtin_strcpy(b, "ab"); __builtin_strcat(b, "cd"); printf("cat %s", b);
  __builtin_strncpy(b, "xy", 2); printf(" %s", b);
  __builtin_memcpy(b, "12", 2); __builtin_memmove(b + 1, b, 2); __builtin_memset(b + 3, 'z', 1);
  printf(" %s\n", b);
  m = __builtin_malloc(8); p = __builtin_calloc(2, sizeof(int));
  printf("heap %d %d\n", m != 0, p[1]); __builtin_free(m); __builtin_free(p);
  p = __builtin_alloca(16); p[0] = 1;
  p = __builtin_assume_aligned(p, 4);
  __builtin_prefetch(p);
  printf("alloca %d %d\n", p[0], __builtin_frame_address(0) != 0 && __builtin_return_address(0) != 0);
  /* "unknown" ((size_t)-1 for types 0/1) is a legal answer, and pxx's */
  printf("objsize %d %d\n", __builtin_object_size(a, 0) == 16 || __builtin_object_size(a, 0) == (size_t)-1,
         __builtin_dynamic_object_size(a, 0) == 16 || __builtin_dynamic_object_size(a, 0) == (size_t)-1);
  printf("va %d\n", sum(3, 1, 2, 3));
  __builtin_ia32_pause();
  if (r == 12345) __builtin_unreachable();
  if (r == 54321) __builtin_abort();
  __builtin_exit(0);
}
