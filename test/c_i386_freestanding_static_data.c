/* pxx half of c_i386_freestanding_static_data (main: _main.c, gcc -m32).
   An i386 --freestanding object bakes its C initialisers into .data and
   relocates every address with R_386_32 (the addend in the slot, SHT_REL):
   values, strings, .data and .bss addresses, a static and an external
   function, an extern variable, struct tables with pointers, array compound
   literals and a packed bit-field table. Before, even `int x = 5;` was a store
   in the init thunk, which --freestanding refuses: 274 files of GRUB 2.14
   i386-pc. feature-c-i386-objects-bake-c-initialisers */
extern int ext_var;
extern int ext_fn(int);
static int helper(int x) { return x * 3; }
int x = 5;
short sa[3] = {1, -2, 3};
const char s[] = "ab";
const char *str = "hello";
int bssv;
int *pb = &bssv;
int *pd = (int *) &x;
int *pe = &ext_var;
int (*fh)(int) = helper;
int (*fe)(int) = ext_fn;
struct P { const char *name; int (*f)(int); short *arr; int n; } tab[] = {
  { "one", helper, &sa[1], 1 }, { "two", ext_fn, (short []) { 7, 8 }, 2 } };
const char **lst = (const char *[]) { "a", "b", 0 };
struct R { unsigned a:21; unsigned b:9; unsigned c:2; } __attribute__((packed)) rr[] = { {5, 6, 1}, {0x1FFFFF, 511, 3} };
int probe(int k) {
  switch (k) {
  case 0: return x * 100 + sa[1] * 10 + sa[2];
  case 1: return s[1] * 1000 + str[4];
  case 2: *pb = 42; return bssv + *pd;
  case 3: return *pe + fh(2) + fe(10);
  case 4: return tab[0].f(1) * 1000 + tab[1].f(2) * 10 + *tab[0].arr + tab[1].arr[1];
  case 5: return tab[1].name[1] * 1000 + lst[1][0] + (lst[2] == 0);
  case 6: return rr[1].a == 0x1FFFFF && rr[1].b == 511 && rr[0].c == 1 ? 1 : 0;
  }
  return -1;
}
