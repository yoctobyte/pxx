/* A const object in a named section, __attribute__((section(".init.rodata")))
   (Linux's __initconst), is read-only: gcc writes the section A. pxx wrote
   WA, and ld -r kept two .init.rodata, gcc's and pxx's. A writable object's
   named section stays WA. The row reads the flags with readelf. */
int f1(int x) { return x + 1; }
struct ops { const char *n; int (*fn)(int); };
static const int tbl[4] __attribute__((section(".init.rodata"), used)) = { 1, 2, 3, 4 };
static const struct ops tab[] __attribute__((section(".init.ops"), used)) = { { "a", f1 } };
static int wr[2] __attribute__((section(".mydata"), used)) = { 5, 6 };
int get(int i) { return tbl[i] + wr[i & 1] + tab[0].fn(i); }
