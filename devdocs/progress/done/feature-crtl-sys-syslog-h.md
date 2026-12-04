---
slug: feature-crtl-sys-syslog-h
track: C
prio: 45
type: feature
status: done
owner: claude-dupwt
created: 2026-12-04
closed: 2026-12-04
found-by: claude-dupwt, systemd 259 census tail (acl-util.c, gcrypt-util.c, blkid-util.c)
tags: [crtl, systemd]
summary: "crtl had <syslog.h> but no <sys/syslog.h>, so a header naming the latter reached the host's, which includes glibc's bits/floatn.h and fails its `#if ... __GNUC_PREREQ (4, 3)`. crtl's <sys/syslog.h> includes <syslog.h>."
---

# crtl: <sys/syslog.h>

glibc keeps the syslog API in <sys/syslog.h> and has <syslog.h> include it;
crtl's is the other way round. Row c_crsysl26 checks the constants against
gcc and that no host header was reached.
