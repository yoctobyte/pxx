/* lib/parser.c: `typedef struct match_token match_table_t[];` as a
   PARAMETER is an array parameter, a pointer (it was the struct). */
#include <stdio.h>
struct match_token { int token; const char *pattern; };
typedef struct match_token match_table_t[];
typedef int row_t[3];
static int first(const match_table_t table, row_t r)
{
    const struct match_token *p;
    for (p = table; p->pattern; p++)
        ;
    return p->token * 100 + (int)sizeof(table) + r[2];
}
static const match_table_t tokens = { { 1, "a" }, { 2, "b" }, { 7, 0 } };
int main(void)
{
    int r[3] = { 1, 2, 3 };
    printf("%d %d\n", first(tokens, r), (int)sizeof(tokens));
    return 0;
}
