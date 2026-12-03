int printf(const char *, ...);
static int ilog2_int(int n) { return 31 - __builtin_clz(n); }
static int ilog2_long(long n) { return 63 - __builtin_clzl(n); }
#define ilog2_var(n) _Generic((n), default: ilog2_int, long: ilog2_long)(n)
#define ilog2_const(n) (8 * (int)sizeof(unsigned long long) - 1 - __builtin_clzll(n))
#define ilog2(n) (__builtin_constant_p(n) ? ilog2_const(n) : ilog2_var(n))
static inline int pick(int *tab, int t)
{
	while (0) { typedef char chk[(!(__builtin_constant_p(t) && t >= 4)) ? 1 : -1]; chk _x; _x[0] = 0; }
	return tab[t];
}
static const char * const caps[] = {
	[ilog2(1 << 1)] = "b",
};
int main(void) { int tab[2] = {5, 6}; printf("%d %s %d\n", (int)(sizeof caps / sizeof caps[0]), caps[1], pick(tab, 1)); return 0; }
