/* <sys/quota.h>: struct dqblk / dqinfo in glibc's layout, the kernel's
   command and valid-bit values, and quotactl reaching the kernel (systemd's
   quota-util.c). Q_GETFMT on a path that is not a block device fails; the
   errno varies by host, so only the failure is printed. */
#include <sys/quota.h>
#include <stdio.h>
#include <stddef.h>
int main(void) {
  struct dqblk q = {0}; struct dqinfo i = {0}; struct if_nextdqblk n;
  q.dqb_curinodes = 7; q.dqb_valid = QIF_ALL; i.dqi_valid = IIF_ALL;
  printf("%d %d %d %d\n", (int)sizeof q, (int)offsetof(struct dqblk, dqb_valid), (int)sizeof i, (int)sizeof n);
  printf("%x %x %d %d %d %d\n", QCMD(Q_GETQUOTA, USRQUOTA), QCMD(Q_GETINFO, PRJQUOTA), QIF_LIMITS, QIF_USAGE, QIF_TIMES, q.dqb_valid);
  printf("%d %d %d %d\n", (int)q.dqb_curinodes, i.dqi_valid, QFMT_VFS_V1, DQF_SYS_FILE);
  unsigned fmt = 0;
  printf("%d\n", quotactl(QCMD(Q_GETFMT, USRQUOTA), "/nonexistent-pxx", 0, (char *)&fmt) < 0);
  return 0;
}
