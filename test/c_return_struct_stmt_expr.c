/* Returning a struct-valued GNU statement expression (and a struct comma)
   segfaulted: the record return copies from the value's address and a comma
   has none. bug-c-returning-a-struct-valued-statement-expression-segfaults */
#include <stdio.h>
typedef struct V { int x, y; } V;
static void ct(V *t, int a, int b) { t->x = a; t->y = b; }
static V mk(int a, int b) { return ({ V t; ct(&t, a, b); t; }); }
static int calls;
static V g = {9, 10};
static V viacomma(void) { return (calls++, g); }
int main(void)
{
    V c = mk(3, 4);
    V d = viacomma();
    printf("%d %d %d %d %d\n", c.x, c.y, d.x, d.y, calls);
    return 0;
}
