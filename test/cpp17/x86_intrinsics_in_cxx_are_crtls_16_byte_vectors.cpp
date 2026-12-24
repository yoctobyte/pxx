// x86 intrinsics in C++ are crtl's: an angled <emmintrin.h> is crtl's header
// ahead of gcc's (whose __builtin_ia32_* pxx lacks), its __pxx_vector_size__
// types are 16-byte vectors in C++ too (they were long long: every intrinsic
// lost its upper half), and its `asm ("sfence" ::: "memory")` parses with C++'s
// `::` token. nlohmann json's SIMD path
// (feature-cxx17-nlohmann-json-simd-path-uses-gcc-intrinsics-headers).
#include <stdio.h>
#include <string.h>
#include <emmintrin.h>
static void pr(const char *n, __m128i v) { unsigned char b[16]; _mm_storeu_si128((__m128i*)b, v); printf("%s", n); for (int i = 0; i < 16; i++) printf(" %02x", b[i]); printf("\n"); }
int main(void) {
  unsigned char buf[32]; for (int i = 0; i < 32; i++) buf[i] = (unsigned char)(i * 37 + 11);
  __m128i a = _mm_loadu_si128((const __m128i*)buf), b = _mm_loadu_si128((const __m128i*)(buf + 16));
  pr("add_epi64", _mm_add_epi64(a,b));
  pr("add_epi8", _mm_add_epi8(a,b));
  pr("andnot", _mm_andnot_si128(a,b));
  pr("and", _mm_and_si128(a,b));
  pr("cmpeq_epi8", _mm_cmpeq_epi8(a,b));
  pr("cmpgt_epi8", _mm_cmpgt_epi8(a,b));
  pr("cmplt_epi8", _mm_cmplt_epi8(a,b));
  pr("cvtsi32", _mm_cvtsi32_si128(0x12345678));
  pr("loadl", _mm_loadl_epi64((const __m128i*)buf));
  pr("loadu", _mm_loadu_si128((const __m128i*)(buf+1)));
  pr("mul_epu32", _mm_mul_epu32(a,b));
  pr("mulhi_epu16", _mm_mulhi_epu16(a,b));
  pr("mullo_epi16", _mm_mullo_epi16(a,b));
  pr("or", _mm_or_si128(a,b));
  pr("set1_16", _mm_set1_epi16(0x1234));
  pr("set1_32", _mm_set1_epi32(0x12345678));
  pr("set1_64x", _mm_set1_epi64x(0x0102030405060708LL));
  pr("set1_8", _mm_set1_epi8(0x7f));
  pr("set_64x", _mm_set_epi64x(0x1111222233334444LL,0x5555666677778888LL));
  pr("setr_8", _mm_setr_epi8(0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15));
  pr("setzero", _mm_setzero_si128());
  pr("shuffle_32", _mm_shuffle_epi32(a,0x1b));
  pr("slli_16", _mm_slli_epi16(a,3));
  pr("slli_32", _mm_slli_epi32(a,7));
  pr("slli_si128", _mm_slli_si128(a,3));
  pr("srli_16", _mm_srli_epi16(a,3));
  pr("srli_64", _mm_srli_epi64(a,13));
  pr("srli_si128", _mm_srli_si128(a,5));
  pr("sub_16", _mm_sub_epi16(a,b));
  pr("subs_epu8", _mm_subs_epu8(a,b));
  pr("unpacklo_64", _mm_unpacklo_epi64(a,b));
  pr("xor", _mm_xor_si128(a,b));
  printf("movemask %d extract %d cvtsi128 %d\n", _mm_movemask_epi8(a), _mm_extract_epi16(a, 3), _mm_cvtsi128_si32(b));
  unsigned char o[16]; memset(o, 0, 16); _mm_storel_epi64((__m128i*)o, b); printf("storel"); for (int i = 0; i < 16; i++) printf(" %02x", o[i]); printf("\n");
  return 0;
}
