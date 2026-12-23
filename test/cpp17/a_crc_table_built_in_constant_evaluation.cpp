#include <initializer_list>
#include <cstdio>
template <long N> struct I { static constexpr long v = N; };
constexpr unsigned crc () { unsigned t[256] = {}; for (unsigned i = 0; i < 256; ++i) { unsigned c = i; for (int k = 0; k < 8; ++k) c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1; t[i] = c; } unsigned r = ~0u; for (char ch : { '1','2','3','4','5','6','7','8','9' }) r = t[(r ^ (unsigned char) ch) & 255] ^ (r >> 8); return ~r; }
int main () { printf ("%lx\n", I<crc ()>::v); }
