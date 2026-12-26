/* main for c_fpic_default_data_lib.c (a pxx -fPIC .so), built by gcc */
#include <stdio.h>
extern int counter;
int get(void);
int (*fp(void))(void);
int *addr(void);
void bump(void);
int stats(void);
int main(void)
{
    bump();
    counter += 10;
    printf("%d %d %d %d %d %d\n", get(), fp()(), *addr(), addr() == &counter, fp() == get, stats());
    return 0;
}
