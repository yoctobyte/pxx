---
slug: feature-crtl-pidfd-spawn-and-setcgroup
track: C
prio: 45
type: feature
status: done
owner: claude-dupwt
created: 2026-12-04
closed: 2026-12-04
found-by: claude-dupwt, systemd 259 census tail (basic/process-util.c posix_spawn_wrapper, user-record tooling, libcrypt-util.c)
tags: [crtl, spawn, systemd]
summary: "pidfd_spawn / pidfd_spawnp, posix_spawnattr_{get,set}cgroup_np + POSIX_SPAWN_SETCGROUP (glibc 2.39), putgrent and libxcrypt's crypt_ra: the last libc names the systemd tail asked for."
---

# crtl: pidfd_spawn, the cgroup spawn attribute, putgrent, crypt_ra

- pidfd_spawn(p) = spawn_common, then pidfd_open of the child. The child
  is not reaped yet, so its pid cannot be recycled in between. If
  pidfd_open fails, the child is killed and reaped and the errno returned.
- POSIX_SPAWN_SETCGROUP (0x100): the child writes "0" into
  <cgroup fd>/cgroup.procs before anything else. A failure there comes
  back as the spawn's error through the existing exec-error pipe, as
  clone3(CLONE_INTO_CGROUP)'s would. posix_spawnattr_t gains __cgroup
  (-1 after init); setflags accepts the bit.
- putgrent (<grp.h>): name:passwd:gid:members.
- crypt_ra (<crypt.h>): crypt_r over a scratch area it reallocs to
  sizeof(struct crypt_data).

Row c_pidsp26 (identical to glibc + libxcrypt). Checked by hand: a
non-cgroup directory fd gives ENOENT, and the caller's own cgroup spawns.
