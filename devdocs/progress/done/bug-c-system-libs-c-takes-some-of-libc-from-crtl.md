---
summary: "C: with --system-libs=c a program on i386 or arm32 did not compile (`__pxx_read is a pxx-internal runtime symbol`), nor did <unistd.h> anywhere; on arm32 glibc's stat() and readdir() filled structs of another layout, silently"
type: bug
prio: 50
track: C
status: done
---
# --system-libs=c takes some of libc from crtl

- `time.h`, `fcntl.h`, `dirent.h`, `sys/stat.h`, `poll.h` and others did not count as libc's, so their bodies came
  from crtl, whose bridge (`__pxx_read`) is not there. Loud: every i386 and arm32 program failed to compile.
- `environ` was still filled by crtl's start code, which is not pulled then: `<unistd.h>` with --system-libs=c was an
  internal error on every target. Loud.
- arm32 had no glibc layout of `struct stat` and called glibc's 32-bit `readdir`, as i386 once did
  (bug-crtl-stat-and-readdir-take-crtl-s-layout-to-i386-glibc). SILENT, also with plain --system-libs: S_ISREG of a
  regular file was 0. Not the default mode of a program, which uses crtl.

All in v458 as well. Found by `make test-c-abi-glibc-oracle`, which no tier ran; it is in the full tier now. Test:
`c_system_libs_c_takes_all_of_libc`.
