/* gcc -m32 side of c_i386_object_bss_keeps_what_code_reaches.c */
#include <stdio.h>

char *bss_name(int level);
char *bss_name_tail(void);
int bss_count(void);
int bss_table(int i, int v);
extern int shared_total;
extern int *const table_mid;

int main(void)
{
    char *a = bss_name(3);
    char *b = bss_name_tail();
    int c1 = bss_count(), c2 = bss_count();
    int t = bss_table(5, 40) + bss_table(6, 7);
    printf("%s %s %d %d %d %d %d\n", a, b, c1, c2, t, shared_total, table_mid[1]);
    return 0;
}
