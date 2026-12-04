/* <gshadow.h> (sgetsgent/fgetsgent/putsgent and the _r readers),
   crypt_preferred_method + crypt_gensalt_ra/_rn, and updwtmpx: the last of
   the systemd census tail's libc names. Salts are checked by shape, since
   libxcrypt encodes the random bytes its own way. */
#define _GNU_SOURCE 1
#include <gshadow.h>
#include <crypt.h>
#include <utmpx.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <sys/stat.h>
static int salt_ok(const char *s, const char *prefix, size_t n) {
  size_t i, p = strlen(prefix);
  if (!s || strncmp(s, prefix, p) != 0 || strlen(s) != p + n) return 0;
  for (i = p; s[i]; i++) if (!strchr("./0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz", s[i])) return 0;
  return 1;
}
int main(void) {
  struct sgrp g, *r; char buf[256]; int i;
  int e = sgetsgent_r("wheel:!:root,adm:alice,bob,carol\n", &g, buf, sizeof buf, &r);
  printf("%d %s %s", e, r->sg_namp, r->sg_passwd);
  for (i = 0; g.sg_adm[i]; i++) printf(" a=%s", g.sg_adm[i]);
  for (i = 0; g.sg_mem[i]; i++) printf(" m=%s", g.sg_mem[i]);
  printf("\n");
  e = sgetsgent_r("empty:x::\n", &g, buf, sizeof buf, &r);
  printf("%d %s %d %d\n", e, r->sg_namp, g.sg_adm[0] == NULL, g.sg_mem[0] == NULL);
  printf("%d\n", sgetsgent_r("wheel:!:root,adm:alice,bob,carol", &g, buf, 20, &r) == ERANGE);
  FILE *f = tmpfile();
  struct sgrp w = { "grp", "*", (char *[]){ "a1", NULL }, (char *[]){ "m1", "m2", NULL } };
  struct sgrp w2 = { "solo", "", (char *[]){ NULL }, (char *[]){ "x", NULL } };
  putsgent(&w, f); putsgent(&w2, f); rewind(f);
  struct sgrp *q;
  while ((q = fgetsgent(f))) printf("got %s %s %s\n", q->sg_namp, q->sg_adm[0] ? q->sg_adm[0] : "-", q->sg_mem[1] ? q->sg_mem[1] : "-");
  fclose(f);
  const char *pm = crypt_preferred_method();
  char *s6 = crypt_gensalt_ra("$6$", 0, NULL, 0), *s5 = crypt_gensalt_ra("$5$", 5000, NULL, 0), *s6r = crypt_gensalt_ra("$6$", 10000, NULL, 0), *s1 = crypt_gensalt_ra("$1$", 0, NULL, 0);
  printf("salt %d %d %d %d %d\n", pm != NULL, salt_ok(s6, "$6$", 16), salt_ok(s5, "$5$", 16), salt_ok(s6r, "$6$rounds=10000$", 16), salt_ok(s1, "$1$", 8));
  free(s6); free(s5); free(s6r); free(s1);
  char path[] = "/tmp/pxx-wtmpx-XXXXXX"; int fd = mkstemp(path); close(fd);
  struct utmpx u; memset(&u, 0, sizeof u); u.ut_type = USER_PROCESS; strcpy(u.ut_user, "pxx");
  updwtmpx(path, &u); updwtmpx(path, &u);
  struct stat st; stat(path, &st); unlink(path);
  printf("wtmpx %d\n", (int)(st.st_size / sizeof u));
  return 0;
}
