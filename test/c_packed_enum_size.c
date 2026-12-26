/* A packed enum is the smallest type that holds its values, as in gcc: the
   attribute before the tag or after the body, signed when a value is
   negative, and laid out at that size in a struct. Linux's
   _cache_table_type static assert depends on it.
   bug-c-packed-enum-is-4-bytes */
#include <stdio.h>
enum a { A1, A2 } __attribute__((packed));
enum __attribute__((packed)) b { B1, B2 = 300 };
enum c { C1 = -1 } __attribute__((packed));
enum d { D1 = 70000 } __attribute__((__packed__));
typedef enum { T1, T2 } __attribute__((packed)) tenum;
enum plain { P1 };
struct s { enum a x; char y; enum b z; };
int main(void)
{
    enum c neg = C1;
    tenum t = T2;
    printf("%zu %zu %zu %zu %zu %zu %zu %d %d\n", sizeof(enum a), sizeof(enum b), sizeof(enum c),
           sizeof(enum d), sizeof(tenum), sizeof(enum plain), sizeof(struct s), (int)neg, (int)t);
    return 0;
}
