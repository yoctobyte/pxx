/* A sibling declarator that points to an array, after a first one that does:
   `T *(*a)[], *(*b)[];` (NetBSD kern_module.c's alloc_required).
   - The comma path read Procs[-1].RetType for the siblings' base, out of
     bounds: with <stdio.h> pulled in, "invalid type kind in IR node".
   - A `*` before a sibling's `(*b)[..]` was dropped (its elements were T,
     not T *), and `[]` went to the constant evaluator. */
#include <stdio.h>
#include <stdlib.h>
struct m { int r; };
int main (void) {
	struct m one = {7}, two = {9};
	struct m *(*a)[], *(*b)[];
	int (*p)[3], q;
	long *(*u)[4], v;
	int i;
	a = calloc (4, sizeof (struct m *));
	(*a)[0] = &one; (*a)[1] = &two;
	b = a;
	for (i = 0; i < 2; i++) printf ("%d ", (*b)[i]->r);
	static int rows[2][3] = {{1, 2, 3}, {4, 5, 6}};
	p = rows; q = p[1][2];
	v = 40; long w = 2, *wp = &w; u = calloc (1, sizeof *u); (*u)[3] = wp;
	printf ("%d %zu %ld %ld %zu\n", q, sizeof q, v + *(*u)[3], (long) sizeof v, sizeof *u);
	return 0;
}
