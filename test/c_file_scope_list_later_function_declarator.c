/* A file-scope declaration list declares EVERY function declarator in it,
   not only a bare first one. pxx split `T f(int), g(int);` but not a list
   whose first declarator is a pointer-returning prototype or a variable, so
   the later function was never declared: Rainyday's kernel/net/net.h
   `int *lo_up_of(struct ns *n), *lo_addr_of(struct ns *n);` gave "call to
   undeclared function: lo_addr_of". Variables in the same lists keep their
   initialisers and types. gcc is the reference.
   bug-c-a-later-function-declarator-in-a-file-scope-list-is-dropped */
#include <stdio.h>

struct ns { int up, addr; };

int *lo_up_of(struct ns *n), *lo_addr_of(struct ns *n);
int a1 = 5, twice(int), arr[3] = { 1, 2, 3 };
static int *pa = &a1, *pick(int k), cnt;
long sq(long), *lp, neg(long);
const char *nm(int), *greeting = "hi";
extern int *mx(int *, int *), base;

int base = 40;

int main(void)
{
	struct ns n = { 7, 9 };
	int x = 3, y = 11;
	long l = 6;
	lp = &l;
	cnt = 2;
	printf("%d %d\n", *lo_up_of(&n), *lo_addr_of(&n));
	printf("%d %d %d %d\n", a1, twice(21), arr[2], (int)sizeof arr);
	printf("%d %d %d\n", *pa, *pick(1), cnt);
	printf("%ld %ld %ld\n", sq(9), *lp, neg(4));
	printf("%s %s\n", nm(0), greeting);
	printf("%d %d\n", *mx(&x, &y), base);
	return 0;
}

int *lo_up_of(struct ns *n) { return &n->up; }
int *lo_addr_of(struct ns *n) { return &n->addr; }
int twice(int v) { return 2 * v; }
static int *pick(int k) { return k ? &arr[k] : &a1; }
long sq(long v) { return v * v; }
long neg(long v) { return -v; }
const char *nm(int k) { return k ? "one" : "zero"; }
int *mx(int *p, int *q) { return *p > *q ? p : q; }
