---
summary: "A C object pxx builds without --system-libs carries crtl's libc as WEAK definitions (malloc, free, realloc, fopen, fread, fclose, getc, fileno, ...). Linked into a program that also uses glibc (g++ objects, libstdc++), those weak definitions preempt libc.so's for every caller in the executable and for libstdc++ (the executable exports them), while glibc's own internals keep glibc's: a crtl FILE reaches glibc (`Fatal error: glibc detected an invalid stdio handle`) and memory one allocator made is freed by the other. cmake built by pxx with its C units in this mode aborted at configure."
type: bug
track: C
prio: 40
status: open
created: 2026-12-23
found-by: claude-dupwt (cmake built by pxx, objects linked with g++)
tags: [cfront, crtl, link, glibc]
blocked-by: []
---
# crtl's weak libc definitions preempt glibc in a mixed link

## Reproduce

cmake 3.31 with its C units (libuv, libarchive, cmListFileLexer.c, ...)
compiled by pxx without --system-libs, the C++ units by pxx or g++, linked by
g++ against glibc. `nm` on cmListFileLexer.c.o shows W fopen, fread,
fclose, getc, ferror, fileno, clearerr, fwrite, malloc, free, realloc.
Configure aborts in the first try_compile with "glibc detected an invalid
stdio handle", or crashes later in the Ninja generator.

With `--system-libs` the same objects call glibc's functions, as gcc's do.

## Question

Should a pxx C object meant for a foreign link default to the system libc,
or should crtl's definitions be local to the object (or hidden, or renamed)
so that they never preempt the libc of the program they are linked into?
Until then, a build that links pxx C objects with glibc must pass
--system-libs.
