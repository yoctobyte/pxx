/* long, long long and int kept apart through folding and casts */
#include <stdio.h>
#define T(e) _Generic((e), int: "int", long: "long", long long: "llong", unsigned long: "ulong", unsigned long long: "ullong", default: "other")
static long long g; static long l; static long long ll0(void) { return 0; } static long l0(void) { return 0; } long long ext(void); long le(void);
int main(void) { puts(T(5LL + 1)); puts(T(g + 1)); puts(T(l + 5LL)); puts(T(ll0() + 1)); puts(T(ext() + 1)); puts(T(l0() + ext())); puts(T(-5LL)); puts(T(~5ULL)); puts(T(1LL << 3)); puts(T((5LL))); puts(T(ll0() * 1)); puts(T(ll0() + l)); puts(T(1 ? ll0() : 0)); puts(T(1 ? g : 0)); puts(T(0 ? 1 : 2LL)); puts(T(1 ? ext() : 1)); puts(T((long long)l)); puts(T((long long)l + 1)); puts(T(-(long long)l)); puts(T((unsigned long)5 + 1LL)); puts(T((g, l))); puts(T(l ? 1 : 1LL)); puts(T(g * 2.0 > 1)); return 0; }
long long ext(void) { return 1; } long le(void) { return 1; }
