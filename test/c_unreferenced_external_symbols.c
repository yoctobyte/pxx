/* An external that only a dropped static inline calls is not named in the
   object's symbol table; one that live code calls is. wayland-util.h's
   wl_fixed_from_double calls round(); gcc's object names neither.
   Checked on x86-64, aarch64, i386 and arm32 objects (--system-libs).
   bug-c-an-unreferenced-external-stays-in-the-symbol-table-as-undefined */
#include <math.h>
#include <stdio.h>

extern int never_defined(int);

static inline int fixed_from_double(double d) { return (int)round(d * 256.0); }
static inline int only_inline(int x) { return never_defined(x); }

int live_caller(const char *s)
{
  return puts(s);
}
