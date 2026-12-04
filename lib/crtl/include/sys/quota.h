/* SPDX-License-Identifier: Zlib */
/* C runtime: <sys/quota.h>, glibc's: struct dqblk / struct dqinfo (the
   if_dqblk / if_dqinfo layouts) and quotactl(2). Without it the HOST's was
   found, whose members are glibc's private __uint64_t ("unknown type name
   '__uint64_t'": systemd's quota-util.c and libc/quota.c).
   feature-crtl-sys-quota-h */
#ifndef PXX_CRTL_SYS_QUOTA_H
#define PXX_CRTL_SYS_QUOTA_H 1

#include <stdint.h>
#include <sys/types.h>
#include <linux/quota.h>

#define dbtob(num) ((num) << 10)
#define btodb(num) ((num) >> 10)
#define fs_to_dq_blocks(num, blksize) (((num) * (blksize)) / 1024)

#define MAX_IQ_TIME 604800
#define MAX_DQ_TIME 604800

#define QUOTAFILENAME "quota"
#define QUOTAGROUP "staff"

#define NR_DQHASH 43
#define NR_DQUOTS 256

struct dqblk {
  uint64_t dqb_bhardlimit;
  uint64_t dqb_bsoftlimit;
  uint64_t dqb_curspace;
  uint64_t dqb_ihardlimit;
  uint64_t dqb_isoftlimit;
  uint64_t dqb_curinodes;
  uint64_t dqb_btime;
  uint64_t dqb_itime;
  uint32_t dqb_valid;
};

#define dq_bhardlimit dq_dqb.dqb_bhardlimit
#define dq_bsoftlimit dq_dqb.dqb_bsoftlimit
#define dq_curspace   dq_dqb.dqb_curspace
#define dq_valid      dq_dqb.dqb_valid
#define dq_ihardlimit dq_dqb.dqb_ihardlimit
#define dq_isoftlimit dq_dqb.dqb_isoftlimit
#define dq_curinodes  dq_dqb.dqb_curinodes
#define dq_btime      dq_dqb.dqb_btime
#define dq_itime      dq_dqb.dqb_itime

#define dqoff(UID) ((off_t)((UID) * sizeof(struct dqblk)))

struct dqinfo {
  uint64_t dqi_bgrace;
  uint64_t dqi_igrace;
  uint32_t dqi_flags;
  uint32_t dqi_valid;
};

int quotactl(int cmd, const char *special, int id, char *addr);

#endif
