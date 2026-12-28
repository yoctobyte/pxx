/* `elem (*p)[0]`: a pointer to an array of zero elements. sizeof *p is 0,
   as gcc says. A pointee length of 0 read as "not an array", so sizeof
   answered the element's size. A kfifo-style union picks its record mode
   from that sizeof: a zero must take the plain path. */
#include <stdio.h>
struct q { unsigned in, out; };
#define FIFO(type, recsize) \
    union { struct q kq; type *ptr; unsigned char (*rectype)[recsize]; }
struct port { FIFO(unsigned char, 0) xmit; };
struct port2 { FIFO(unsigned char, 2) xmit; };

static const char *mode(unsigned long recsize)
{
    return recsize ? "record" : "plain";
}

int main(void)
{
    struct port p;
    struct port2 r;
    __typeof__((&p.xmit) + 1) t = &p.xmit;
    unsigned char (*z)[0] = 0;
    int (*y)[3] = 0;
    printf("%zu %zu %zu %zu %s %s\n", sizeof(*t->rectype), sizeof(*r.xmit.rectype),
           sizeof(*z), sizeof(*y), mode(sizeof(*t->rectype)),
           mode(sizeof(*(&r.xmit)->rectype)));
    return 0;
}
