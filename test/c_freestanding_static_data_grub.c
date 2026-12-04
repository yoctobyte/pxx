/* pxx half of c_freestanding_static_data_grub (main: _main.c, built by gcc).
   Found by the GRUB 2.14 census (feature-nodisx-grub-built-by-pxx):
   - a packed bit-field record array in .data: the access window of the last
     element reached past the object and the store was refused (unidata.c);
   - an array compound literal decayed in a member initialiser, lowered to
     (literal, temp), had no .data form (tests/legacy_password_test.c);
   - __builtin_{add,sub,mul}_overflow_p (libtasn1 decoding.c).
   A freestanding object has no .init_array, so each must be baked. */
struct R { unsigned start:21; unsigned len:9; unsigned bidi:5; unsigned comb:8; unsigned mir:1; unsigned join:3; } __attribute__((packed));
struct R tab[] = { {0x41, 26, 3, 0, 0, 0}, {0x1F600, 80, 10, 230, 1, 5}, {0x10FFFF, 511, 31, 255, 1, 7} };
struct V { char **args; int argc; char entered[8]; int exp; } vec[] = {
  { (char *[]) { (char *) "hello", (char *) 0 }, 1, "hello", 1 },
  { (char *[]) { (char *) "--md5", (char *) "$1$x", (char *) 0 }, 2, "hell", 0 },
};
unsigned long tabv(int i) { return ((unsigned long)tab[i].start << 32) | (tab[i].len << 20) | (tab[i].bidi << 15) | (tab[i].comb << 4) | (tab[i].mir << 3) | tab[i].join; }
const char *vs(int i, int k) { return vec[i].args[k]; }
const char *ve(int i) { return vec[i].entered; }
int vn(int i) { return vec[i].argc * 10 + vec[i].exp; }
int ovp(unsigned long a, unsigned long b) { return __builtin_mul_overflow_p(a, b, (unsigned int)0) * 100 + __builtin_add_overflow_p(a, b, (long)0) * 10 + __builtin_sub_overflow_p(a, b, (unsigned char)0); }
