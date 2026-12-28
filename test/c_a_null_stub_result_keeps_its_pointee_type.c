/* A static function whose whole body is `return NULL;` is a constant-
   returning one, but its result keeps the pointer type it is declared
   with: `stub(n)->field` in a branch never taken still compiles, and
   `stub(n) + 2` moves two elements, not two bytes. */
#include <stdio.h>

struct pair { int left; int right; };

static struct pair *no_pair(int n) { return ((void *)0); }

int right_of(int n)
{
	if (n > 100)
		return no_pair(n)->right;
	return n * 3;
}

static int first_of(int n)
{
	if (n < 0)
		return (*no_pair(n)).left;
	return n + 4;
}

int main(void)
{
	long two_on = (long)(no_pair(1) + 2);
	long one_on = (long)(no_pair(2) + 1);
	struct pair *p = no_pair(3);
	int seen = 0;
	if (!p)
		seen = 5;
	printf("%d %d %ld %ld %d\n", right_of(7), first_of(9), two_on, one_on, seen);
	return 0;
}
