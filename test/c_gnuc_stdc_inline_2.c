#if defined (__GNUC_STDC_INLINE__)
#define XI extern __inline__ __attribute__ ((__gnu_inline__))
#else
#define XI extern __inline__
#endif
XI int twice (int x) { return 2 * x; }
int other (int x) { return twice (x) + 1; }
int twice (int x) { return x + x; }
