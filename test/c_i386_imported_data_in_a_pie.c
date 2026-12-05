/* An i386 object that reads and writes variables it IMPORTS from glibc
 * (optind, environ, stderr), linked by gcc -m32 -pie -Wl,-z,text.
 *
 * The object used to reach them PC-relatively, R_386_PC32 against the
 * symbol, and GNU ld refuses that in a PIE ("relocation R_386_PC32 against
 * `optind@@GLIBC_2.0': not supported"). Each import is now loaded from a
 * private pointer slot in .data, filled by an R_386_32 data relocation.
 * tools/check_i386_pie_imports.sh; the gcc side is _main.c.
 * bug-a-i386-object-reads-an-imported-variable-pc-relatively-so-a-pie-refuses-it */
#include <stdio.h>
#include <unistd.h>

extern char **environ;

int use_imports(void)
{
  int before = optind;
  optind = before + 6;
  optind += 1;
  fputs("pie: through stderr\n", stderr);
  return (environ != 0 && environ[0] != 0) * 1000 + before * 100 + optind;
}

/* only a dead function reads this import; the object must not name it */
extern int pxx_never_defined_anywhere;
static int dead_reader(void) { return pxx_never_defined_anywhere; }
