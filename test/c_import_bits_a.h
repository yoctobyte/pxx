#ifndef C_IMPORT_BITS_A_H
#define C_IMPORT_BITS_A_H
#include <stdlib.h>
static inline unsigned Swap32a(unsigned x) { return __builtin_bswap32(x); }
static inline int Lz(unsigned x) { return __builtin_clz(x); }
#endif
