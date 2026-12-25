#include <stdlib.h>
static inline unsigned Swap16c(unsigned x) { return __builtin_bswap16(x); }
