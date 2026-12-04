/* SPDX-License-Identifier: Zlib */
#ifndef PXX_CRTL_LINUX_RAID_MD_P_H
#define PXX_CRTL_LINUX_RAID_MD_P_H 1

/* <linux/raid/md_p.h> -- md's on-disk format. ONLY THE DISK STATE BIT
   NUMBERS, which mdu_disk_info_t.state (<linux/raid/md_u.h>) carries: a
   caller tests `state & (1 << MD_DISK_ACTIVE)'. The superblock layouts
   (mdp_super_t, the 1.x superblock) are absent for the reason md_u.h gives:
   a wire layout with no consumer and no layout probe.

   The numbers are measured with gcc against the host's kernel headers
   (2026-12-05). Found building GRUB 2.14's grub-core/osdep/linux/getroot.c,
   which tests MD_DISK_ACTIVE and MD_DISK_REMOVED. */

#define MD_DISK_FAULTY        0
#define MD_DISK_ACTIVE        1
#define MD_DISK_SYNC          2
#define MD_DISK_REMOVED       3
#define MD_DISK_CLUSTER_ADD   4
#define MD_DISK_CANDIDATE     5
#define MD_DISK_WRITEMOSTLY   9
#define MD_DISK_FAILFAST     10
#define MD_DISK_JOURNAL      18

#endif /* PXX_CRTL_LINUX_RAID_MD_P_H */
