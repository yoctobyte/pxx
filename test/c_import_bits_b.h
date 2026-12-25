static inline unsigned long long Swap64b(unsigned long long x) { return __builtin_bswap64(x); }
static inline int Pop(unsigned x) { return __builtin_popcount(x); }
