---
slug: feature-crtl-sys-quota-h
track: C
prio: 50
type: feature
status: done
owner: claude-dupwt
created: 2026-12-04
closed: 2026-12-04
found-by: claude-dupwt, systemd 259 census tail (shared/quota-util.c, libc/quota.c)
tags: [crtl, systemd]
summary: "crtl had no <sys/quota.h>, so the host's was found, whose struct dqblk members are glibc's private __uint64_t ('unknown type name __uint64_t in a struct member'). Added <sys/quota.h> (dqblk, dqinfo, quotactl), <linux/quota.h> (kernel commands, QIF_/IIF_ bits, if_* structs)."
---

# crtl: <sys/quota.h> and <linux/quota.h>

- include/linux/quota.h: MAXQUOTAS, USR/GRP/PRJQUOTA, QCMD, Q_SYNC ..
  Q_GETNEXTQUOTA, QFMT_*, QIF_* and IIF_* bits, DQF_*, if_dqblk,
  if_nextdqblk, if_dqinfo. Kernel values (uapi). Netlink names left out.
- include/sys/quota.h: glibc's struct dqblk / dqinfo over uint64_t,
  dq_* accessors, dbtob/btodb, quotactl.
- src/sys/quota.c: quotactl via SYS_quotactl (ENOSYS without one).
  Header added to runtime_all.h; crtl_names.inc regenerated (901).

Row c_crquota26 (gcc-identical): sizes/offsets, QCMD values, bits, and a
failing quotactl reaching the kernel.
