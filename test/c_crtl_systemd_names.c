/* Names the systemd 259 census reached that crtl lacked: every Linux
   address family, SOCK_DCCP, IFTODT/DTTOIF, AT_EACCESS, F_OFD_*, PRIO_MIN/
   MAX, CLONE_PIDFD, the SIGILL/FPE/SEGV/BUS si_codes, TIOCGPKT, TIOCINQ,
   TIOCGPTPEER, PR_SET_KEEPCAPS and PR_SET_MM_*, UTMPX_FILE, and the access()
   modes from <fcntl.h> (os-util.c includes no <unistd.h>). Values must equal
   glibc's. */
#define _GNU_SOURCE 1
#include <fcntl.h>
#include <stdio.h>
#include <sys/socket.h>
#include <dirent.h>
#include <sys/stat.h>
#include <sys/resource.h>
#include <sched.h>
#include <signal.h>
#include <sys/ioctl.h>
#include <sys/prctl.h>
#include <utmpx.h>
int main(void) {
  printf("%d %d %d %d %d %d %d %d\n", AF_APPLETALK, AF_DECnet, AF_BRIDGE, AF_MPLS, AF_VSOCK,
         AF_XDP, PF_MCTP, AF_ROUTE);
  printf("%d %d %d %d\n", SOCK_DCCP, IFTODT(S_IFDIR), DTTOIF(DT_REG) == S_IFREG, AT_EACCESS);
  printf("%d %d %d %d %d %d\n", F_OFD_GETLK, F_OFD_SETLK, F_OFD_SETLKW, PRIO_MIN, PRIO_MAX, CLONE_PIDFD);
  printf("%d %d %d %d %d\n", ILL_BADSTK, FPE_FLTSUB, SEGV_ACCERR, BUS_ADRERR, BUS_MCEERR_AO);
  printf("%#x %#x %#x\n", (unsigned)TIOCGPKT, (unsigned)TIOCINQ, (unsigned)TIOCGPTPEER);
  printf("%d %d %d %d\n", PR_SET_KEEPCAPS, PR_SET_MM, PR_SET_MM_ARG_START, PR_SET_MM_MAP_SIZE);
  printf("%s %d %d\n", UTMPX_FILE, F_OK, W_OK | R_OK | X_OK);
  return 0;
}
