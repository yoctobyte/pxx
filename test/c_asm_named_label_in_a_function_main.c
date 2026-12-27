#include <stdio.h>
extern unsigned long label_offset(void);
extern int (*label_fn(void))(void);
int main(void)
{
    unsigned long off = label_offset();
    printf("%d %d\n", off > 0 && off < 64, label_fn()());
    return 0;
}
