/* sizeof over redundant parentheses still answers as gcc does, while a
   parenthesised TYPE NAME in them is refused (see
   c_a_cast_with_no_operand_is_refused_fail.c).
   bug-c-a-cast-with-no-operand-was-accepted */
#include <stdio.h>
struct s { int a; char b[10]; };
int main(void)
{
    struct s v, *p = &v;
    char *cp = 0;
    long l = 3;
    printf("%d %d %d %d %d %d %d %d %d\n", (int)sizeof ((v)), (int)sizeof (((v))), (int)sizeof ((int[]){1, 2, 3}),
           (int)sizeof (((char *)cp)[0]), (int)sizeof ((p)->b), (int)sizeof ((long)l), (int)sizeof (((int)l + 1)),
           (int)sizeof ((struct s *)0)->b, (int)sizeof ((unsigned char)1));
    return 0;
}
