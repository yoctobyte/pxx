---
title: "crtl: stat and readdir handed crtl's struct layouts to i386 glibc"
status: done
owner: claude-dupwt
prio: 40
area: crtl
created: 2026-12-05
closed: 2026-12-05
found-by: claude-dupwt (MicroPython v1.24.1 unix port, i386 objects by pxx --system-libs; os.listdir gave ['', '', ''])
---

Under --system-libs the calls go to the host glibc but the declarations,
and the structs, are crtl's. On x86-64 crtl's struct stat was matched to
glibc's (bug-crtl-struct-stat-is-not-glibc-s-layout-on-x86-64) and crtl's
struct dirent is the kernel's linux_dirent64, which IS glibc's dirent there.
On i386 neither held:

- struct dirent: crtl's is dirent64 (d_name at 19, 276 bytes); glibc's
  `readdir` returns the 32-bit struct (d_name at 11). Every name read empty.
- struct stat: crtl's 80-byte order went to glibc's `stat`, which writes its
  88-byte 32-bit struct: S_ISDIR/S_ISREG wrong, sizes and inodes wrong, and
  8 bytes written past the caller's struct.

Fix, only for `__i386__` with the new predefine `__PXX_SYSTEM_LIBC__` (the
host's C library backs crtl's declarations, CHeaderUsesSystemLib('unistd')):

- struct stat and struct stat64 are glibc's i386 struct stat64 (96 bytes,
  32-bit __st_ino at 12, 64-bit st_ino at 88), and stat/fstat/lstat/fstatat
  are declared with asm labels onto glibc's stat64/fstat64/lstat64/fstatat64;
- readdir, scandir, alphasort and versionsort onto readdir64, scandir64,
  alphasort64 and versionsort64, which take crtl's dirent64-shaped struct.

crtl's own (non --system-libs) i386 build is unchanged. arm32 and riscv32
glibc are not covered: no such libc on plexus to check against
(feature-crtl-struct-stat-is-the-host-libc-layout-on-every-target keeps them).

Test test/c_i386_system_libs_stat_and_readdir.c, row c_statdir386: the object
linked by gcc -m32 prints what gcc -m32 prints (readdir and scandir names,
stat/lstat/fstat on a file, a directory and a symlink).
