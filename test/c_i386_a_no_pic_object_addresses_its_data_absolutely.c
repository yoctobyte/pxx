/* An i386 object built -fno-pic addresses its data absolutely (R_386_32)
   and carries no PC anchor, as gcc -fno-pic does; an extern variable of
   another object too, through its own symbol (no slot, so no R_386_PC32
   at all). Linked -no-pie. */
#include <stdio.h>

extern int shared_count;            /* defined in the helper object */
static int counter = 5;
static short halfword;
int table[4] = {10, 20, 30, 40};
static const char *names[] = {"zero", "one", "two"};
static int bss_word;
static int add1(int x) { return x + 1; }
static int (*op)(int) = add1;

int main(void)
{
	int i, s = 0;
	for (i = 0; i < 4; i++)
		s += table[i];
	counter += s;
	halfword = 7;
	bss_word = op(counter);
	shared_count += 2;
	printf("%d %d %d %s %s %d\n", counter, halfword, bss_word, names[2],
	       names[0], shared_count);
	return 0;
}
