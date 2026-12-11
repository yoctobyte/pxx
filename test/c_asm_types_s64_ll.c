/* SPDX-License-Identifier: Zlib */
/* <asm/types.h>'s __s64/__u64 are long long, as Linux's, and
   <linux/types.h>'s __le64/__be64 are __u64: e2fsprogs'
   ext2_types.h redeclares them so, and int64_t (long on LP64) made the
   typedefs conflict (gcc: "conflicting types for __s64"). pxx neither
   rejects the clash nor tells long from long long in _Generic yet, so here
   the redeclaration compiles and runs; gcc -fsyntax-only on lib/crtl/include
   is the sharp check. */
#include <asm/types.h>
#include <linux/types.h>
#include <linux/fiemap.h>
#include <linux/fs.h>
static int as_linux (void)
{
  __s64 x = 0; __u64 y = 0;
  return _Generic (x, long long: 1, default: 0) + _Generic (y, unsigned long long: 1, default: 0);
}
typedef signed long long __s64;
typedef unsigned long long __u64;
/* and the __le/__be spellings, on __u16/__u32/__u64 as Linux has them */
typedef __u16 __le16;
typedef __u16 __be16;
typedef __u32 __le32;
typedef __u32 __be32;
typedef __u64 __le64;
typedef __u64 __be64;
int main (void)
{
  __s64 a = -40; __u64 b = 82;
  if (as_linux () != 2)
    return 3;
  return (int) (a + (__s64) b);
}
