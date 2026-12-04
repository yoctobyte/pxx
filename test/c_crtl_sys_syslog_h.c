/* <sys/syslog.h> is crtl's own (it includes <syslog.h>), not the host's,
   which pulled glibc's bits/floatn.h into the TU (systemd acl-util.c). */
#include <sys/syslog.h>
#include <stdio.h>
int main(void) {
  printf("%d %d %d %d %d\n", LOG_ERR, LOG_DAEMON, LOG_MAKEPRI(LOG_AUTHPRIV, LOG_NOTICE), LOG_FAC(LOG_LOCAL3), LOG_UPTO(LOG_INFO));
  return 0;
}
