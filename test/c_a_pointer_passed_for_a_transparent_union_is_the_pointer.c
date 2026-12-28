/* A pointer passed for a __transparent_union__ parameter is passed as the
   pointer itself, the union's one word. Linux's release_pages(pages + keep,
   n) takes such a union (release_pages_arg); pxx copied the union from the
   address the pointer held, so the callee got the first page, not the array.
   The callee here is compiled by pxx too and reads the union normally; a
   caller passing a real union value is unchanged. */
#include <stdio.h>

struct pg { int id; };
struct fo { int id; int extra; };

typedef union {
    struct pg **pages;
    struct fo **folios;
} pages_arg __attribute__((__transparent_union__));

static int sum_ids(pages_arg arg, int nr)
{
    int i, s = 0;
    for (i = 0; i < nr; i++)
        s += arg.pages[i]->id;
    return s;
}

int main(void)
{
    struct pg a = { 1 }, b = { 20 }, c = { 300 };
    struct pg *arr[3] = { &a, &b, &c };
    struct fo f = { 4000, 0 };
    struct fo *fs[1] = { &f };
    struct pg **p = arr;
    pages_arg u;
    u.pages = arr + 1;
    printf("%d %d %d %d\n", sum_ids(p, 3), sum_ids(arr + 2, 1),
           sum_ids((pages_arg){ .folios = fs }, 1), sum_ids(u, 2));
    return 0;
}
