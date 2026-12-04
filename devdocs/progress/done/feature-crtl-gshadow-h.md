---
slug: feature-crtl-gshadow-h
track: C
prio: 45
type: feature
status: done
owner: claude-dupwt
created: 2026-12-04
closed: 2026-12-04
found-by: claude-dupwt, systemd 259 census tail (user-record tooling, libcrypt-util.c, utmp-wtmp.c)
tags: [crtl, systemd]
summary: "<gshadow.h> (struct sgrp, getsgnam_r & co, fgetsgent, putsgent), libxcrypt's crypt_preferred_method / crypt_gensalt / _rn / _ra for $6$ $5$ $1$, and updwtmpx / updwtmp."
---

# crtl: <gshadow.h>, crypt_gensalt, updwtmpx

- <gshadow.h> + src/gshadow.c: one parser (sgetsgent_r) lays the line and
  both NULL-terminated lists into the caller's buffer, ERANGE when short;
  fgetsgent_r skips malformed lines; getsgnam_r scans /etc/gshadow (no
  file = not found, 0); static non-_r wrappers; putsgent.
- <crypt.h>: crypt_preferred_method ("$6$", the best method crypt() here
  has), crypt_gensalt_rn/_ra/plain: getrandom entropy (or the caller's
  rbytes), crypt base64, `rounds=N$` unless N is the default 5000 (left
  out, as libxcrypt does).
- updwtmpx (<utmpx.h>) and updwtmp (<utmp.h>): one O_APPEND write.

Row c_crgsh26 (identical to gcc + libxcrypt; salts checked by shape).
