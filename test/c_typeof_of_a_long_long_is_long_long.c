/* typeof of an expression of type unsigned long long (here a struct member
   declared through a typedef of a typedef) is unsigned long long, not
   unsigned long: a _Generic over it picks the long long association, as
   Linux's virtio_cread picks virtio_to_cpu's __virtio64 one. */
#include <stdio.h>

typedef unsigned long long wide_t;
typedef wide_t le_wide_t;
typedef unsigned int mid_t;

struct regs { le_wide_t span; unsigned long count; long long delta; mid_t flags; };
struct regs bank;

#define KIND(x) _Generic((x), unsigned long long: 1, unsigned long: 2, \
                              long long: 3, long: 4, unsigned int: 5, default: 9)

int main(void)
{
	typeof(((struct regs *)0)->span) a = 0;
	typeof(bank.count) b = 0;
	typeof(bank.delta) c = 0;
	typeof(bank.flags) d = 0;
	typeof(a + 1) e = 0;
	long long plain = 7;
	typeof(plain) f = 0;
	printf("%d %d %d %d %d %d\n", KIND(a), KIND(b), KIND(c), KIND(d), KIND(e), KIND(f));
	return (int)(a + b + c + d + e + f);
}
