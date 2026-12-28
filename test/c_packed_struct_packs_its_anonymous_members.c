/* A packed struct packs its anonymous union and struct members too, and
   #pragma pack caps them, as it does a named member. The anonymous member
   kept its own alignment: Linux's packed struct alt_instr (two s32, an
   anonymous union of a u32 and its bitfields, two u8) was 16 bytes, not 14,
   and apply_alternatives walked the table at the wrong stride. An unpacked
   struct still aligns its anonymous members. */
#include <stdio.h>
#include <stddef.h>

struct alt {
    int instr_offset;
    int repl_offset;
    union {
        struct { unsigned cpuid : 16; unsigned flags : 16; };
        unsigned ft_flags;
    };
    unsigned char instrlen;
    unsigned char replacementlen;
} __attribute__((__packed__));

struct __attribute__((packed)) mid { char c; struct { int a; }; char d; };

#pragma pack(push, 2)
struct capped { char c; union { int i; }; char d; };
#pragma pack(pop)

struct plain { char c; union { int i; }; char d; };

static struct alt tab[3] = {
    { 1, 2, { { 3, 4 } }, 5, 6 },
    { 7, 8, { { 9, 10 } }, 11, 12 },
    { 13, 14, { { 15, 16 } }, 17, 18 },
};

int main(void)
{
    int n = 0;
    for (struct alt *a = tab; a < tab + 3; a++) n += a->instrlen + a->replacementlen + a->cpuid;
    printf("%zu %zu %d %d\n", sizeof(struct alt), sizeof tab, n, tab[2].flags);
    printf("%zu %zu %zu\n", sizeof(struct mid), offsetof(struct mid, a), offsetof(struct mid, d));
    printf("%zu %zu\n", sizeof(struct capped), offsetof(struct capped, i));
    printf("%zu %zu\n", sizeof(struct plain), offsetof(struct plain, i));
    return 0;
}
