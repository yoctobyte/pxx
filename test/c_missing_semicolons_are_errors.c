/* Each CASE is an error in C; the one without a number compiles. The row in the
   Makefile compiles this file once per case. A `;` used to be optional. */
int g(int);
int main(void)
{
    int x = 3;
#if CASE == 1
    x = 12 7;
#elif CASE == 2
    x 5;
#elif CASE == 3
    x++ x++;
#elif CASE == 4
    g(1) g(2);
#elif CASE == 5
    int z = 4 5;
#elif CASE == 6
    int z 5;
#elif CASE == 7
    return x x;
#elif CASE == 8
    x = 1
#elif CASE == 9
    do x++; while (x < 5) x = 2;
#elif CASE == 10
    if (x) x = 1 else x = 2;
#elif CASE == 11
    for (;;) break
#elif CASE == 12
    x = 089;
#elif CASE == 13
    for (x = 0 x < 3; x++) ;
#endif
    return x;
}
