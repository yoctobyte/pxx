/* In a packed struct gcc keeps a bit-field at the running bit cursor even
   when it crosses a sizeof(T) boundary. pxx moved it to the next unit, so
   GRUB's grub_unicode_compact_range was 7 bytes, not 6. Prints sizes, the
   raw bytes of static and run-time-written objects, and read-back values:
   all must match gcc.
   bug-c-a-packed-bitfield-may-cross-its-unit-in-gcc-and-pxx-moves-it-to-the-next */
#include <stdio.h>
#include <string.h>

struct grub_range {
    unsigned start:21, len:9, bidi_type:5, comb_type:8, bidi_mirror:1, join_type:3;
} __attribute__((packed));

struct a30 { unsigned a:30, c:5, d:12; } __attribute__((packed));
struct a28 { unsigned a:28, c:8, d:9; } __attribute__((packed));
struct a30b { unsigned a:30, c:5, d:9; } __attribute__((packed));
struct wide { unsigned char t; unsigned long long x:60, y:7; } __attribute__((packed));
struct after { unsigned a:30, c:5; char tail; } __attribute__((packed));

static struct grub_range tab[3] = {
    { 0x10ffff, 300, 17, 200, 1, 5 },
    { 0x1234, 1, 2, 3, 0, 7 },
    { 0x0abcde, 511, 31, 255, 1, 6 },
};

static void dump(const char *nm, const void *p, size_t n)
{
    const unsigned char *b = p;
    printf("%s:", nm);
    for (size_t i = 0; i < n; i++) printf(" %02x", b[i]);
    printf("\n");
}

int main(void)
{
    printf("sizes %zu %zu %zu %zu %zu %zu\n", sizeof(struct grub_range), sizeof(struct a30),
           sizeof(struct a28), sizeof(struct a30b), sizeof(struct wide), sizeof(struct after));
    dump("tab", tab, sizeof tab);
    for (int i = 0; i < 3; i++)
        printf("tab[%d] %x %u %u %u %u %u\n", i, tab[i].start, tab[i].len, tab[i].bidi_type,
               tab[i].comb_type, tab[i].bidi_mirror, tab[i].join_type);

    struct a30 x; memset(&x, 0xa5, sizeof x);
    x.a = 0x2aaaaaaa; x.c = 0x13; x.d = 0xfed;
    dump("a30", &x, sizeof x);
    printf("a30 %x %x %x\n", x.a, x.c, x.d);
    x.c++; x.d ^= 0x111;
    dump("a30'", &x, sizeof x);

    struct a28 y; memset(&y, 0, sizeof y);
    y.a = 0xfffffff; y.c = 0x81; y.d = 0x155;
    dump("a28", &y, sizeof y);
    printf("a28 %x %x %x\n", y.a, y.c, y.d);

    struct a30b z; memset(&z, 0xff, sizeof z);
    z.a = 1; z.c = 0; z.d = 0x100;
    dump("a30b", &z, sizeof z);
    printf("a30b %x %x %x\n", z.a, z.c, z.d);

    struct wide w; memset(&w, 0x3c, sizeof w);
    w.t = 9; w.x = 0xfedcba987654321ull; w.y = 0x55;
    dump("wide", &w, sizeof w);
    printf("wide %u %llx %x\n", w.t, (unsigned long long)w.x, w.y);

    struct after r[2]; memset(r, 0x77, sizeof r);
    r[0].a = 5; r[0].c = 31; r[0].tail = 'q';
    r[1].a = 0x3fffffff; r[1].c = 1; r[1].tail = 'z';
    dump("after", r, sizeof r);
    printf("after %x %x %c %x %x %c\n", r[0].a, r[0].c, r[0].tail, r[1].a, r[1].c, r[1].tail);
    return 0;
}
