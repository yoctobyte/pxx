/* Returning a struct past a __attribute__((cleanup)) variable: the value
   is computed into a struct temporary, then the cleanups run, then it is
   returned (Linux's ioapic_read_entry: guard(raw_spinlock_irqsave)(..);
   return __ioapic_read_entry(..);). Small (registers) and large (memory)
   structs. */
#include <stdio.h>
struct small { unsigned w1, w2; };
struct big { long a[5]; };
static int order[8], n;
static void unlock(int *p) { order[n++] = *p; }
static struct small read_small(int k) { struct small s = { k, k * 2 }; order[n++] = 100 + k; return s; }
static struct small locked_small(int k)
{
    int g __attribute__((cleanup(unlock))) = k;
    return read_small(k);
}
static struct big locked_big(int k)
{
    int g __attribute__((cleanup(unlock))) = 50 + k;
    struct big b = { { k, k + 1, k + 2, k + 3, k + 4 } };
    order[n++] = 200 + k;
    return b;
}
int main(void)
{
    struct small s = locked_small(3);
    struct big b = locked_big(7);
    printf("%u %u %ld %ld |", s.w1, s.w2, b.a[0], b.a[4]);
    for (int i = 0; i < n; i++) printf(" %d", order[i]);
    printf("\n");
    return 0;
}
