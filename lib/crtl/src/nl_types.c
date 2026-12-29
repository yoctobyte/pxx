/* SPDX-License-Identifier: Zlib */
/* C runtime: <nl_types.h>, for a system without message catalogues. */
#include <nl_types.h>
#include <errno.h>

nl_catd catopen(const char *name, int flag)
{
  (void)name; (void)flag;
  errno = ENOENT;
  return (nl_catd)-1;
}

char *catgets(nl_catd cat, int set, int number, const char *string)
{
  (void)cat; (void)set; (void)number;
  return (char *)string;
}

int catclose(nl_catd cat)
{
  (void)cat;
  errno = EBADF;
  return -1;
}
