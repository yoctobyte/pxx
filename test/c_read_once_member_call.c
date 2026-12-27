/* READ_ONCE(n->output)(n, skb) (include/net/neighbour.h): a call through
   a statement expression whose value is a function-pointer member, copied
   into the expression's temporary. */
#include <stdio.h>
struct neighbour { int (*output)(struct neighbour *n, int skb); int v; };
#define __unqual_scalar_typeof(x) typeof(_Generic((x), char: (char)0, int: (int)0, long: (long)0, default: (x)))
#define __READ_ONCE(x) (*(const volatile __unqual_scalar_typeof(x) *)&(x))
#define READ_ONCE(x) ({ (void)0; __READ_ONCE(x); })
static int out(struct neighbour *n, int skb) { return n->v + skb; }
int main(void)
{
    struct neighbour nb = { out, 40 }, *n = &nb;
    printf("%d %d %d\n", READ_ONCE(n->output)(n, 2), __READ_ONCE(n->output)(n, 1),
           ({ n->output; })(n, 3));
    return 0;
}
