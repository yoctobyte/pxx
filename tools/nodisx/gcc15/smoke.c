/* smoke.c: what build.sh's new gcc 4.7.4 compiles and runs (-O2 -lm) */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct node { int key; struct node *next; };

static int cmp(const void *a, const void *b)
{
    return *(const int *)a - *(const int *)b;
}

static unsigned long fib(unsigned n) { return n < 2 ? n : fib(n - 1) + fib(n - 2); }

int main(void)
{
    int v[8] = { 5, 3, 9, 1, 7, 2, 8, 4 };
    struct node *head = 0, *n;
    long long sum = 0;
    char buf[64];
    int i;
    qsort(v, 8, sizeof v[0], cmp);
    for (i = 0; i < 8; i++) {
        n = malloc(sizeof *n);
        n->key = v[i] * v[i];
        n->next = head;
        head = n;
    }
    for (n = head; n; n = n->next) sum += n->key;
    snprintf(buf, sizeof buf, "%d%d%d", v[0], v[3], v[7]);
    printf("%s %lld %lu %.4f %zu\n", buf, sum, fib(25), sqrt(2.0) * cos(0.5), strlen(buf));
    return 0;
}
