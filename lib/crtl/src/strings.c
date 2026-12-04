/* SPDX-License-Identifier: Zlib */
/* <strings.h>'s linkable half: strcasecmp and strncasecmp. The header keeps
   bcmp, bcopy, bzero, index, rindex and ffs as static bodies (see its note
   on bcmp and the Pascal name binding). feature-crtl-strcasecmp-strtoq-linkable */
#include <strings.h>
#include <ctype.h>

int strcasecmp(const char *a, const char *b) {
  int ca, cb;
  for (;;) {
    ca = tolower((unsigned char)*a);
    cb = tolower((unsigned char)*b);
    if (ca != cb)
      return ca - cb;
    if (ca == 0)
      return 0;
    a++;
    b++;
  }
}

int strncasecmp(const char *a, const char *b, size_t n) {
  int ca, cb;
  size_t i;
  for (i = 0; i < n; i++) {
    ca = tolower((unsigned char)a[i]);
    cb = tolower((unsigned char)b[i]);
    if (ca != cb)
      return ca - cb;
    if (ca == 0)
      return 0;
  }
  return 0;
}

