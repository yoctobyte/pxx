/* crtl's <emmintrin.h> and <tmmintrin.h> (inline asm over a struct __m128i),
   checked against gcc's: every lane printed. Covers the packed-integer
   encodings asmenc gained for them (paddusb .. pmaddubsw, the by-xmm shifts,
   pshuflw/pshufhw, pmovmskb). feature-c-x86-simd-intrinsics-for-pixman */
#include <stdio.h>
#include <emmintrin.h>
#include <tmmintrin.h>

static void show(const char *n, __m128i v)
{
    unsigned char b[16];
    int i;
    _mm_storeu_si128((__m128i *)b, v);
    printf("%s", n);
    for (i = 0; i < 16; i++) printf(" %02x", b[i]);
    printf("\n");
}

int main(void)
{
    unsigned char src[16] = { 0, 17, 34, 51, 68, 85, 102, 119, 136, 153, 170, 187, 204, 221, 238, 255 };
    __m128i a = _mm_loadu_si128((const __m128i *)src);
    __m128i b = _mm_set_epi16(1000, -2000, 3000, -4000, 5000, -6000, 7000, -8000);
    __m128i c = _mm_set1_epi16(0x0080);
    __m128i z = _mm_setzero_si128();
    show("adds_epu8", _mm_adds_epu8(a, a));
    show("adds_epu16", _mm_adds_epu16(b, c));
    show("add_epi16", _mm_add_epi16(b, c));
    show("sub_epi16", _mm_sub_epi16(b, c));
    show("mullo", _mm_mullo_epi16(b, c));
    show("mulhi_epu16", _mm_mulhi_epu16(b, c));
    show("madd", _mm_madd_epi16(b, c));
    show("packus16", _mm_packus_epi16(b, c));
    show("packs32", _mm_packs_epi32(b, c));
    show("unpacklo8", _mm_unpacklo_epi8(a, z));
    show("unpackhi8", _mm_unpackhi_epi8(a, z));
    show("unpacklo16", _mm_unpacklo_epi16(a, b));
    show("unpackhi16", _mm_unpackhi_epi16(a, b));
    show("unpacklo64", _mm_unpacklo_epi64(a, b));
    show("srli16", _mm_srli_epi16(b, 3));
    show("srli32", _mm_srli_epi32(b, 7));
    show("slli32", _mm_slli_epi32(b, 5));
    show("srai32", _mm_srai_epi32(b, 9));
    show("and", _mm_and_si128(a, b));
    show("or", _mm_or_si128(a, b));
    show("xor", _mm_xor_si128(a, b));
    show("cmpeq8", _mm_cmpeq_epi8(a, _mm_set1_epi8(85)));
    show("cmpeq32", _mm_cmpeq_epi32(a, a));
    show("cmpgt32", _mm_cmpgt_epi32(b, z));
    show("cmplt16", _mm_cmplt_epi16(b, z));
    show("shuf32", _mm_shuffle_epi32(a, _MM_SHUFFLE(0, 1, 2, 3)));
    show("shuflo", _mm_shufflelo_epi16(a, _MM_SHUFFLE(1, 0, 3, 2)));
    show("shufhi", _mm_shufflehi_epi16(a, _MM_SHUFFLE(2, 3, 0, 1)));
    show("set32", _mm_set_epi32(1, 2, 3, 4));
    show("cvt", _mm_cvtsi32_si128(0x12345678));
    show("loadl", _mm_loadl_epi64((const __m128i *)src));
    show("maddubs", _mm_maddubs_epi16(a, b));
    show("abs16", _mm_abs_epi16(b));
    show("shuffle8", _mm_shuffle_epi8(a, _mm_set_epi8(0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15)));
    printf("movemask %x cvtsi128 %d\n", _mm_movemask_epi8(a), _mm_cvtsi128_si32(b));
    return 0;
}
