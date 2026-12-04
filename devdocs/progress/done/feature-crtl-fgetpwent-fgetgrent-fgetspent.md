---
slug: feature-crtl-fgetpwent-fgetgrent-fgetspent
track: C
prio: 45
type: feature
status: done
owner: claude-dupwt
created: 2026-12-04
closed: 2026-12-04
found-by: claude-dupwt, systemd 259 census tail r13 (basic/user-util.c fgetpwent_sane & co)
tags: [crtl, systemd]
summary: "fgetpwent, fgetgrent and fgetspent: the get*ent readers over a caller's stream. getpwent's loop became pw_next(fp), which also keeps a last line with no newline at EOF (it was dropped, unlike glibc and the grp/shadow parsers here)."
---

# crtl: fgetpwent, fgetgrent, fgetspent

- pwd.c: pw_next(fp) is getpwent's loop over any stream. A line that
  filled the buffer is drained and skipped; a final line with no newline
  is now kept (getpwent dropped it). fgetpwent = pw_next(stream).
- grp.c: fgetgrent = gr_next(stream, ...), with the same static buffers as
  getgrent.
- shadow.c: getspent's loop moved into fgetspent, and getspent calls it.

Row c_fgetent26 (glibc-identical): entries in order, a malformed line
skipped, a last line with no newline kept. cpwd, c_crtlbb26, c_crtldb26,
c_grsurv26 and c_crtl_reentrant_lookups are unchanged.
