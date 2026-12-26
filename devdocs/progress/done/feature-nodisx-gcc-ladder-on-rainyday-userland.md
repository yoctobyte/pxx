---
slug: feature-nodisx-gcc-ladder-on-rainyday-userland
title: "Nodisx: the gcc ladder builds with Rainyday's from-source userland only"
track: nodisx
prio: 60
type: feature
status: done
created: 2026-12-25
found-by: Pixx (Nodisx ticket 0012, ask 3)
owner: pxx2
blocked-by: []
summary: "gcc 4.8.5, 14.3 and 15.2 build and pass their smoke programs with only the Nodisx userland (toybox, mksh, busybox, GNU make, xz, bzip2, zstd, curl) as /bin and /usr: no host tool reachable."
---

Pixx's question: today's recipes run on a Linux host with bash, GNU tools
and perl. Do they run on what a Nodisx install has, where configure is
the risk?

The userland: /data/projects/nodisx/userland-pxx-4c8c9a2659 (Pixx), the
installed bin, sbin, usr/bin and usr/sbin of a Nodisx install, every part
compiled on site by pxx (toybox 0.8.15, mksh, GNU make 4.4.1, pdpmake,
xz, bzip2, zstd, busybox 1.36.1, curl, ...). No perl, m4, bison, flex or
makeinfo.

How it ran (seven, 2 cores, JOBS=1): bwrap with that set bound as /bin,
/sbin and /usr (the host's /usr not mounted at all, so #!/bin/sh and
make's SHELL are mksh), a private /tmp, a cleared environment, PATH and
the recipes' new HOSTPATH = /bin:/sbin:/usr/bin:/usr/sbin. The compilers
of the earlier rungs and pxx are static and come from the work
directories. Every recipe used to append the host's /usr/bin:/bin after
its compilers; HOSTPATH (default that) replaces it.

| rung | built by | result | wall | job peak |
|---|---|---|---|---|
| 4.8.5 | g++ 4.7.4 (g47cxx2) | PASS, smoke/smoke-cxx/smoke-eh | 113 min | 4.7 GB |
| 14.3 | g++ 4.8.5 built in the sandbox (g48v) | PASS, the three smoke programs | 251 min | 7.4 GB |
| 15.2 | g++ 14.3 (g14, host-built) | PASS, smoke.c/.cc/-eh | 347 min | 8.9 GB* |

*page cache; the per-compile peaks are in
feature-nodisx-gcc-ladder-every-rung-within-8-gb. Seven jobs
20261225-111942-cc4d, 20261225-131336-289f, 20261225-131342-8aea.

Nothing needed fixing: gmp is configured generic (M4=m4-not-needed, so
m4 is not used), gcc's release tarballs carry their generated parsers,
and the recipes already pass MAKEINFO=true. The 15.2 rung ran in parallel
with 14.3, so its g++ 14.3 was the earlier host-built one, not g14v; the
chain g47 -> g48v -> g14v -> 15.2 all in the sandbox is one more run if
wanted. The 4.7.4 rung (record/replay, onsite.sh) is sh only already.

## The whole chain at once, recorded and installed (2026-12-26)

tools/nodisx/gcc/record.sh (host side: fetch, build 4.7.4 with pxx,
record it, write the recipe), onsite.sh (the target side: replay 4.7.4
with pxx, then configure and make 4.8.5, 14.3, 15.2, each built by the
one before) and install.sh (DESTDIR: the result installed
self-contained under LIBDIR, default /usr/lib/gcc-ladder, specs pointing
at crtl's headers, as/ld/the anchor in libexec, usr/bin links). The ten
tarballs are in sources.lock. One seven job ran record.sh and then
onsite.sh, every rung in the sandbox, each built by the previous rung's
output (job 20261225-190452-369b, JOBS=4):

| Rung | Wall at JOBS=4 |
|---|---|
| 4.7.4 (pxx, replayed) | 39 min |
| 4.8.5 | 33 min |
| 14.3 | 63 min |
| 15.2 | 109 min |

307 minutes in all. The installed 15.2 then compiled Linux 6.18
(feature-nodisx-linux-6-18-built-by-the-ladder-gcc-15).
