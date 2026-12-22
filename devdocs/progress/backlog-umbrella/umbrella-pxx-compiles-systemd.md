---
slug: umbrella-pxx-compiles-systemd
title: "pxx compiles systemd, and the result boots as PID 1"
track: C
prio: 50
type: umbrella
status: open
created: 2026-11-27
found-by: owner (yoctobyte), via a Nodisx session
owner: pxx2
blocked-by: []
summary: "Toss systemd at pxx: a large, modern, all-C code base (GNU C everywhere: cleanup attributes, typeof, statement expressions, _Generic, a lot of Linux UAPI). Done when systemd's own test suite passes on the pxx build as on gcc's, and the pxx-built systemd boots a userland to multi-user in QEMU on Linux (later on Rainyday, whose side is its own ticket there). Not for today; meant as a long-running stress source."
---

# pxx compiles systemd

Owner, 2026-11-27: *"gnome or systemd would be things that challenge the
kernel. and pxx."* and *"pxx improves fastest by just tossing code at it."*

systemd is all C (no C++), so it is a fair target now. It leans hard on
GNU C:
- `__attribute__((cleanup))` (the `_cleanup_free_` style is everywhere);
- typeof, statement expressions, _Generic and _Static_assert;
- `__builtin_*` (overflow, constant_p, types_compatible_p);
- section tricks (`_section_("SYSTEMD_...")` arrays read back by name);
- and every corner of Linux UAPI: netlink, BPF, seccomp, mount API,
  pidfd, cgroups, fanotify, keyring.

That makes it a good source of cfront and crtl tickets, like the GPU
census was.

## How

- Pin the current stable release (URL + sha256).
- systemd builds with meson. As with the tools/nodisx recipes, record once
  on a build host: meson setup with gcc as the reference, and take the
  compile list from `compile_commands.json` plus the generated sources
  (python and gperf outputs). Then replay it through pxx. The meson replay
  is a generic tool that GLib/GTK and Panorama's wlroots need too: give it
  a child ticket.
- Dependencies, each compiled by pxx too: libcap, libmount/libblkid
  (util-linux is done in tools/nodisx), libseccomp, libxcrypt, kmod,
  optionally openssl, acl, xz/zstd/lz4 (xz and zstd done).
- Start with a census as claude-dupwt did for the GPU drivers: every
  compile command, replayed, first errors grouped. Fix and re-run.

## Slices

1. **libsystemd + libudev for Panorama** (pxx2, started 2026-11-28): sd-bus,
   sd-event and libudev, static, compiled by pxx (`--shared-runtime
   --threadsafe`) for the all-pxx Panorama link. Method: meson setup with
   most features off, `ninja` only the two static libraries, then replay the
   units those targets built. Census and first-error groups go here as they
   come. Needs libcap compiled by pxx first (also on the dependency list
   above).

   Census, systemd 259 (meson --auto-features=disabled, static-libsystemd,
   static-libudev; 662 units = 209 libsystemd.a + 453 libudev.a, which
   carries its own copies of basic/ and shared/):
   - libcap 2.75 (plain make, ccrec): 7/7 after feature-crtl-pipe2.
   - 2026-11-28 start: 150/662. First errors: 187 host <uchar.h>/<printf.h>
     dragging glibc bits/floatn.h, 134 _Generic, 110 __builtin_imaxabs.
   - after feature-crtl-uchar-h, feature-crtl-printf-h-parse-printf-format,
     feature-c-builtin-abs-family, feature-c-generic-on-a-cast-or-conditional-pointer:
     392/662. Next groups: incomplete struct statx (68) and other
     incomplete-type sizeofs (49), pthread_mutex_t/pthread_t in a struct (39),
     _Generic leftovers (18), LINE_MAX, gettid, struct iovec, typeof.
   - after feature-crtl-statx-file-handle-open-how,
     feature-crtl-pthread-types-in-sys-types-h, feature-crtl-dirent64-and-getdents64:
     487/662. Next: _Generic over pointer expressions pxx cannot yet type
     (49: struct members, call results, const arrays, p[i], p + n; pointee
     const is tracked for variables only), then a tail of crtl names
     (LINE_MAX 12, gettid 10, AT_NO_AUTOMOUNT, syncfs, exp10, close_range,
     renameat2, AF_*, PR_*, ...) and typeof of an untyped expression (7).
   - after feature-c-generic-on-a-cast-or-conditional-pointer part 2
     (members, calls, elements, p + n, const arrays): 525/662.
   - 2026-11-29, after feature-crtl-limits-h-system-limits and
     feature-crtl-gettid-syncfs-close-range-renameat2: 563/662. Next groups:
     typeof of an untyped expression (7), expected ')' (5), AF_BRIDGE and
     IFTODT (4 each), host bits/floatn.h `__GNUC_PREREQ` in #if (4),
     siginfo_t `_sifields` (4) and waitid (2), `__uint64_t` (3), exp10 (3),
     AT_RANDOM (3), then a tail of 1-2 each (AF_VSOCK/XDP/MPLS, PR_SET_MM,
     PR_SET_KEEPCAPS, AT_PHDR, F_OFD_SETLK, F_OK/W_OK, dup3, strerrorname_np,
     get_current_dir_name, CLONE_PIDFD, PRIO_MIN/MAX, TIOCGPKT, ...).
   - after feature-c-typeof-of-a-void-expression (and the silent
     bug-c-a-subscript-of-pointer-arithmetic-on-a-struct-has-no-record,
     found reducing typesafe_qsort): 569/662. The typeof group is gone;
     _Generic "no matching association" is 3 (was 2).
   - 2026-12-04 (claude-dupwt, the tail by agreement with pxx2), replaying
     the 93 failing units with `--threadsafe --shared-runtime`: 36/93, so
     605/662. Fixed on the way: crtl's FILE and DIR tags (systemd forward-
     declares `struct _IO_FILE` / `struct __dirstream`; 76 units), a
     redefinition of a crtl macro no longer hides it from crtl (S_ISDIR in
     glob.c), and a batch of crtl constants (feature-crtl-systemd-census-
     names, which lists the groups still open). Without --shared-runtime
     there is one more failure class: crtl's resolv.c sees systemd's
     override netinet/in.h (bug-c-crtl-sources-share-their-header-tags-with-
     the-program has the notes).
   - 2026-12-04 later (claude-dupwt): the tail went 36 -> 72 -> 86 -> 91 ->
     93/93 with `--threadsafe --shared-runtime`, so the slice compiles
     662/662 (on 23f1052b63, pushed as 7137e0bf64). Fixed on the way:
     `__builtin_constant_p` of a call, `T (*p)[]`, _Generic on a const
     compound literal, <gshadow.h>, crypt_gensalt, GLOB_ALTDIRFUNC and
     GLOB_BRACE, clone() without CLONE_VM, pidfd_spawn, and fgetpwent and
     friends. Next for this slice: link the two static libraries into a
     test program and run something (pxx2's Panorama link).
   - 2026-12-22 (pxx2): libsystemd LINKS AND RUNS. Its 209 units replayed
     with `--threadsafe --shared-runtime` (208, then 209 after the cast fix
     below), linked by `pxx --link` with a pxx-built API test (sd_id128
     round trip, an sd_event timer loop, sd_bus_open_system + GetId + an
     unknown method's error name). Output identical to the same program on
     gcc's libsystemd.a. Fixed on the way:
     - `(int64_t) (double) v->value.integer` (sd-json.c) was taken for a
       float constant group and lost `v`;
     - a section attribute's name was lowercased, so
       `__start_SYSTEMD_BUS_ERROR_MAP` found nothing;
     - crtl's new mount API (fsopen, fsmount, fsconfig, fspick, move_mount,
       open_tree, mount_setattr).
   - 2026-12-22 later (pxx2): libudev LINKS AND RUNS too: 453/453 units
     (452, then exec-util.c after an array-of-fn-pointer parameter lost its
     element signature, `callbacks[i](...)`), linked by pxx --link with an API
     test (udev_device_new_from_syspath on lo: sysname, subsystem, the ifindex
     attribute; udev_enumerate over "net"). Output identical to gcc's
     libudev.a. crtl gained <gnu/libc-version.h> (empty answers: not glibc).
     Slice 1 is done: both static libraries build and run from pxx.
     Next: slice 2, systemd's own unit tests (meson test) on a pxx build.
     (Objects with other named sections were compiled before the section fix;
     a fresh replay picks them up.)

## Done when

1. Every unit compiles with pxx (census at 0 failures).
2. `meson test` (systemd's own unit tests) gives the same results on the
   pxx build as on gcc's.
3. The pxx-built systemd boots a userland (Debian or Arch rootfs, its
   systemd replaced) to multi-user.target in QEMU on Linux.
4. Later, on Rainyday: the kernel side is Rainyday's own ticket. Gaps
   found there go to the rainyday session, not worked around here.

No workarounds: systemd's source stays as upstream wrote it. A construct
pxx refuses is a pxx ticket.
