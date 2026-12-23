/* memcpy, memmove, memset and memcmp against byte loops: every length to 80
   and some long ones, every alignment, every overlap distance to 40, and
   nothing written outside the block */
#include <stdio.h>
#include <string.h>

static unsigned char a[1400], b[1400];
static unsigned seed = 1;
static int bad;

static void fill(void)
{
    int i;
    for (i = 0; i < 1400; i++) {
        seed = seed * 1103515245u + 12345u;
        a[i] = b[i] = (unsigned char)(seed >> 16);
    }
}

static void same(const char *what, int n, int x, int y)
{
    int i;
    for (i = 0; i < 1400; i++)
        if (a[i] != b[i]) {
            if (bad++ < 5) printf("%s n=%d %d %d: byte %d\n", what, n, x, y, i);
            return;
        }
}

static int sign(int v) { return (v > 0) - (v < 0); }

int main(void)
{
    void *(*volatile cpy)(void *, const void *, size_t) = memcpy;
    void *(*volatile mov)(void *, const void *, size_t) = memmove;
    void *(*volatile set)(void *, int, size_t) = memset;
    int (*volatile cmp)(const void *, const void *, size_t) = memcmp;
    unsigned char t[700];
    int k, n, i, x, y;
    long runs = 0;
    for (k = 0; k <= 84; k++) {
        n = k <= 80 ? k : k == 81 ? 127 : k == 82 ? 128 : k == 83 ? 255 : 601;
        fill();
        for (x = 0; x < 8; x++) {
            for (y = 0; y < 8; y++) {
                if (cpy(a + 700 + x, a + 16 + y, n) != a + 700 + x) bad++;
                for (i = 0; i < n; i++) b[700 + x + i] = b[16 + y + i];
                same("memcpy", n, x, y);
                runs++;
            }
            if (set(a + 16 + x, 0x1a5 + n, n) != a + 16 + x) bad++;
            for (i = 0; i < n; i++) b[16 + x + i] = (unsigned char)(0x1a5 + n);
            same("memset", n, x, 0);
        }
        fill();
        for (y = -40; y <= 40; y++) {
            if (mov(a + 100 + y, a + 100, n) != a + 100 + y) bad++;
            for (i = 0; i < n; i++) t[i] = b[100 + i];
            for (i = 0; i < n; i++) b[100 + y + i] = t[i];
            same("memmove", n, y, 0);
            runs++;
        }
        for (i = 0; i < n; i++) {
            fill();
            memcpy(a + 700, a + 3, n);
            if (cmp(a + 700, a + 3, n) != 0) bad++;
            a[700 + i] ^= 0x80;
            if (n > i + 1) a[700 + n - 1] ^= 1;
            if (sign(cmp(a + 700, a + 3, n)) != (a[700 + i] > a[3 + i] ? 1 : -1)) {
                if (bad++ < 5) printf("memcmp n=%d at %d\n", n, i);
            }
            if (cmp(a + 700, a + 3, i) != 0) bad++;
            if (n > 100) i += 6;
        }
    }
    printf("%ld runs, %d bad\n", runs, bad);
    return bad != 0;
}
