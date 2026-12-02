/* A file-scope compound literal inside a struct (or array) initialiser has
   static storage (C 6.5.2.5p5). pxx replayed the initialiser in the init
   thunk and gave the literal a slot in that thunk's frame, so the global
   pointed at a dead stack slot: `a.instances->count` read 5, not 1.
   Record and array literals, nested literals, a struct array, a value only
   known at run time, a literal written through, and both literals kept
   apart. Same output as gcc.
   bug-c-a-file-scope-compound-literal-in-an-initialiser-lives-in-mains-frame */
#include <stdio.h>
#include <string.h>

struct il { const int *list; unsigned char count; };
struct desc { const int *ops; const struct il *instances; int flag; };
static const int ops_x = 42;
static const struct desc a = { .ops = &ops_x, .instances = &(const struct il){ .count = 1 }, .flag = 5 };
static const struct desc b = { .ops = &ops_x, .instances = &(const struct il){ .count = 2 }, .flag = 6 };

/* an array literal in a member, and a literal inside a literal */
static const struct il lists = { .list = (const int[]){ 3, 4, 5 }, .count = 3 };
static const struct desc nested = {
    .instances = &(const struct il){ .list = (const int[]){ 7, 8 }, .count = 2 },
    .flag = 9 };

/* a struct array whose elements each point at their own literal */
static const struct desc table[] = {
    { .instances = &(const struct il){ .count = 10 }, .flag = 11 },
    { .instances = &(const struct il){ .count = 12 }, .flag = 13 },
    { .instances = &(const struct il){ .count = 14 }, .flag = 15 },
};

/* writable literal; its value depends on another global's address */
struct node { struct node *next; int v; };
static struct node tail_node = { 0, 99 };
struct holder { struct node *head; int n; };
static struct holder h = { .head = &(struct node){ .next = &tail_node, .v = 1 }, .n = 2 };

static void clobber(void)
{
    volatile char junk[256];
    memset((char *)junk, 0x5a, sizeof junk);
}

int main(void)
{
    clobber();
    printf("%d %d %d %d\n", a.instances->count, a.flag, b.instances->count, b.flag);
    printf("lists %d %d %d n=%d\n", lists.list[0], lists.list[1], lists.list[2], lists.count);
    printf("nested %d %d n=%d f=%d\n", nested.instances->list[0], nested.instances->list[1],
           nested.instances->count, nested.flag);
    for (int i = 0; i < 3; i++)
        printf("table %d %d %d\n", i, table[i].instances->count, table[i].flag);
    printf("distinct %d\n", a.instances != b.instances && table[0].instances != table[1].instances);
    h.head->v += 40;
    printf("chain %d %d %d\n", h.head->v, h.head->next->v, h.n);
    clobber();
    printf("again %d %d %d\n", a.instances->count, table[2].instances->count, h.head->v);
    return 0;
}
