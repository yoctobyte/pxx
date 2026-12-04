/* fgetpwent / fgetgrent / fgetspent over a stream the caller opened
   (systemd reads an offline root's /etc files this way): every entry in
   order, a malformed line skipped, a last line with no newline kept. */
#define _GNU_SOURCE 1
#include <pwd.h>
#include <grp.h>
#include <shadow.h>
#include <stdio.h>
#include <string.h>
static FILE *mem(const char *s) { FILE *f = tmpfile(); fputs(s, f); rewind(f); return f; }
int main(void) {
  FILE *f = mem("root:x:0:0:root:/root:/bin/sh\nbad line\nann:x:1000:100:Ann B:/home/ann:/bin/bash\nlast:x:5:6::/:/sbin/nologin");
  struct passwd *p;
  while ((p = fgetpwent(f))) printf("pw %s %u %u [%s] %s %s\n", p->pw_name, p->pw_uid, p->pw_gid, p->pw_gecos, p->pw_dir, p->pw_shell);
  fclose(f);
  f = mem("wheel:x:10:root,ann\nempty:x:20:\nnogid\nusers:x:100:ann");
  struct group *g;
  while ((g = fgetgrent(f))) {
    printf("gr %s %u", g->gr_name, g->gr_gid);
    for (int i = 0; g->gr_mem[i]; i++) printf(" %s", g->gr_mem[i]);
    printf("\n");
  }
  fclose(f);
  f = mem("root:!:19000:0:99999:7:::\nann:$6$x$y:19001::::::\n");
  struct spwd *s;
  while ((s = fgetspent(f))) printf("sp %s %s %ld %ld\n", s->sp_namp, s->sp_pwdp, s->sp_lstchg, s->sp_max);
  fclose(f);
  return 0;
}
