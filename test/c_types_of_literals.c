#include <stdio.h>
#include <stdarg.h>
#define T(x) printf("%s %d %s\n", #x, (int)sizeof(x), _Generic((x), int:"int", unsigned:"uint", unsigned short:"ushort", char:"char", long:"long", unsigned long:"ulong", long long:"llong", unsigned long long:"ullong", default:"?"))
static long long va(int n, ...) { va_list a; va_start(a, n); long long r = va_arg(a, long long); va_end(a); return r; }
enum big { B = 0x80000000, C = 1 }; enum neg { N = -1, M = 0x7fffffff };
int main(void) {
  T(2147483647); T(2147483648); T(4294967295); T(4294967296); T(0x7fffffff); T(0x80000000); T(0xffffffff); T(0x100000000); T(037777777777);
  T(2147483648U); T(2147483648L); T(0x80000000L); T(4294967296U); T(1L); T(1UL); T(1LL); T(9223372036854775807); T(0xffffffffffffffff);
  T(-2147483648); T(2147483648 - 1); T(1 ? 1 : 2147483648); T(B); T(C); T(N); T('a'); T(1 << 2); T(sizeof 1); T((char)1 + (short)2); T(1u + 1L);
  printf("%lld %lld\n", -2147483648, 2147483648 * 2); printf("%lld\n", va(1, 2147483648)); printf("%d %d\n", -2147483648 < 0, 2147483648 > -1);
  printf("%lld %lld\n", 2147483648 / -1, 4294967295 + 1); long long q = 3000000000; printf("%lld %d\n", q, q == 3000000000); printf("%d\n", -1 < 0x80000000); printf("%d\n", -1 < 2147483648);
#if -1 < 0x80000000 && 2147483648 * 4 > 0
  puts("pp");
#endif
  T(u'a'); T(U'a'); T('a'); T(u"ab"[0]); T(U"ab"[0]); T("ab"[0]); T(u'a'+1); printf("%d %d\n", u'\xffff' > 0, (int)u'\xffff'); printf("%d\n", -1 < u'a'); return 0; }
