/* i386 inline asm the way Linux's bitops and its 16-bit setup code write
   it: bt/bts/btr/btc on memory and registers, set<cc>, "+m" outputs whose
   address calls a function, a segment override on a memory operand (%ss
   here, which equals %ds in a flat process), and a lock prefix. */
#include <stdio.h>

static int calls;
static int at(int n) { calls++; return n; }

static inline void set_bit(int nr, volatile unsigned long *addr)
{
	asm volatile("btsl %1,%0" : "+m" (*(volatile long *)addr) : "Ir" (nr));
}

static inline void clear_bit(int nr, volatile unsigned long *addr)
{
	asm volatile("lock; btrl %1,%0" : "+m" (*(volatile long *)addr) : "Ir" (nr));
}

static inline int test_bit(int nr, const void *addr)
{
	unsigned char v;
	asm("btl %2,%1; setc %0" : "=qm" (v) : "m" (*(const unsigned long *)addr), "Ir" (nr));
	return v;
}

static inline int flip(unsigned x, int nr)
{
	asm("btcl %1,%0" : "+r" (x) : "r" (nr));
	return x;
}

static inline int is_zero(unsigned x)
{
	unsigned char z;
	asm("testl %1,%1; setz %0" : "=q" (z) : "r" (x));
	return z;
}

static inline unsigned read_ss(const unsigned *p)
{
	unsigned v;
	asm volatile("movl %%ss:%1,%0" : "=r" (v) : "m" (*p));
	return v;
}

int main(void)
{
	unsigned long bits = 0;
	static unsigned long more[2];
	static int g[3] = {1, 2, 3};
	unsigned word = 77;
	int n = 9;

	set_bit(3, &bits); set_bit(0, &bits); set_bit(n, &bits);
	clear_bit(0, &bits); set_bit(5, &more[1]);
	asm("addl $100, %0" : "+m" (g[at(2)]));
	asm("movl $40, %0" : "=m" (g[0]));
	printf("%lu %lu %d %d %d %d %d %d %d %d %d %u\n", bits, more[1],
	       test_bit(3, &bits), test_bit(4, &bits), test_bit(n, &bits),
	       flip(6, 1), is_zero(0), is_zero(7), g[0], g[2], calls, read_ss(&word));
	return 0;
}
