/* SPDX-License-Identifier: Zlib */
/* gcc-built driver for c_nostdinc_environ_is_libcs.c (a pxx object). */
#define _GNU_SOURCE 1
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
const char *pxx_short_name (void);
int pxx_env_count (void);
int main (void)
{
  int n = 0;
  while (environ[n]) n++;
  printf ("%d %d\n", strcmp (pxx_short_name (), program_invocation_short_name) == 0,
          pxx_env_count () == n && n > 0);
  return 0;
}
