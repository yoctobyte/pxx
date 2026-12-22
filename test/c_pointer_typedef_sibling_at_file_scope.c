/* `T *a, *b;` at file scope with T a pointer typedef: b is T * too
   (gcc 4.7.4 ira-int.h `live_range_t *ira_start_point_ranges,
   *ira_finish_point_ranges;`). b came out one level short.
   bug-c-a-file-scope-sibling-of-a-pointer-typedef-lost-a-level */
#include <stdio.h>
struct lr { int v; struct lr *next; };
typedef struct lr *lr_t;
extern lr_t *starts, *finishes;
static struct lr n1 = { 7, 0 }, n2 = { 9, 0 };
static lr_t sa[2] = { &n1, 0 }, fa[2] = { &n2, 0 };
lr_t *starts = sa, *finishes = fa;
int main(void)
{
    lr_t r, q;
    int s = 0;
    for (r = starts[0]; r != NULL; r = r->next) s += r->v;
    for (q = finishes[0]; q != NULL; q = q->next) s += q->v * 10;
    printf("%d %d\n", s, (int)sizeof(finishes[0]));
    return 0;
}
