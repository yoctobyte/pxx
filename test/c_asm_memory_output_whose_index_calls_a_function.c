/* A "+m" output whose address is computed with a function call (Linux's
   local_dec on in_flight[op_is_write(req_op(req))]) is evaluated once: the
   call happens once and the asm decrements the element it picked. */
#include <stdio.h>

static int calls;
static long slots[4] = { 10, 20, 30, 40 };

static int pick(int n)
{
	calls++;
	return n & 3;
}

static void drop_one(long *v)
{
	__asm__ __volatile__("decq %0" : "+m" (*v));
}

int main(void)
{
	__asm__ __volatile__("decq %0" : "+m" (slots[pick(6)]));
	__asm__ __volatile__("addq $5, %0" : "+m" (slots[pick(1)]));
	drop_one(&slots[pick(3)]);
	printf("%ld %ld %ld %ld %d\n", slots[0], slots[1], slots[2], slots[3], calls);
	return 0;
}
