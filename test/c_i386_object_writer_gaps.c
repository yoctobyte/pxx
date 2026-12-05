/* i386 object writer gaps, found building GRUB i386-pc with pxx.
   Checked by tools/check_i386_obj.sh (linked by gcc -m32, the oracle).
   1. an alias (__attribute__((alias))) is a symbol of its own;
   2. an external only a dead static calls is not named (no UND, link clean);
   3. an unreferenced global in a named section lands in that section;
   4. a big array this object only declares `extern` reserves no .bss;
   5. a one-function object carries no class release chain;
   6. the runtime's string literals no live code reads are not in .data,
      and a literal this object does use still reads right after the cut
      (Obj386DropDeadLiterals moves every later data offset). */
int base_fn(int x) { return x * 3; }
int alias_fn(int x) __attribute__((alias("base_fn")));
int base_var = 42;
extern int alias_var __attribute__((alias("base_var")));
static int dead_user(void) { extern int never_defined(void); return never_defined(); }
static const char lic[] __attribute__((section(".module_license"), used)) = "LICENSE=GPLv3+";
extern int big_table[100000];
int read_big(int i) { return big_table[i]; }
const char *greet(void) { return "hi from pxx"; }
