/* A const object in a named section, __attribute__((section(".init.rodata")))
   (Linux's __initconst), is read-only: gcc writes the section A. pxx wrote
   WA, and ld -r kept two .init.rodata, gcc's and pxx's. One holding an
   address is A only in a kernel (-mcmodel=kernel), as gcc -fno-pic writes
   it; elsewhere a PIE link may take the object, and it stays WA. A writable
   object's named section stays WA. `T *const` is a const object too.
   The row reads the flags with readelf, in both modes. */
int f1(int x) { return x + 1; }
struct ops { const char *n; int (*fn)(int); };
static const int tbl[4] __attribute__((section(".init.rodata"), used)) = { 1, 2, 3, 4 };
static const struct ops tab[] __attribute__((section(".init.ops"), used)) = { { "a", f1 } };
static const char *const names[] __attribute__((section(".init.names"), used)) = { "x", "y" };
static int wr[2] __attribute__((section(".mydata"), used)) = { 5, 6 };
int get(int i) { return tbl[i] + wr[i & 1] + tab[0].fn(i) + names[i & 1][0]; }
