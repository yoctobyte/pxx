/* A static function that only returns NULL, the kernel's !CONFIG_OF stub
   `of_find_device_by_node(np) { return NULL; }`: its result stored in a
   local and then tested, as drivers/pci/remove.c does, folds, so the call
   behind the test is gone, the way gcc drops it. unregister_dev is never
   defined; this file links only if that call is dropped. A pointer that
   is also passed on or set to something else keeps every read. */
#include <stdio.h>
#include <stddef.h>

struct pd { int dev; };
extern void unregister_dev(struct pd *p);

static struct pd *find_dev(int n) { return ((void *)0); }

static int calls;
static struct pd one = { 7 };

static void unreg(int n)
{
    struct pd *pdev;
    pdev = find_dev(n);
    if (!pdev)
        return;
    unregister_dev(pdev);
}

static int tests(int n)
{
    struct pd *p;
    int r = 0;
    p = find_dev(n);
    if (p == NULL) r += 1;
    if (p != 0) unregister_dev(p);
    if (!p) r += 10;
    return r;
}

static void note(struct pd *p) { calls += p ? p->dev : 100; }

static int kept(int n)
{
    struct pd *p;
    p = find_dev(n);
    note(p);
    if (n > 2) p = &one;
    note(p);
    return p ? p->dev : -1;
}

int main(void)
{
    int a, b, c;
    unreg(3);
    a = tests(1);
    b = kept(1);
    c = kept(5);
    printf("%d %d %d %d\n", a, b, c, calls);
    return 0;
}
