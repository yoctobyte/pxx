---
title: "C: a crtl build that needs a host-libc symbol links it dynamically without a word"
status: done
owner: ""
prio: 50
area: cfront
created: 2026-12-04
found-by: rainyday (captest, credtest, evtest, efaulttest came out as dynamic ELFs)
---

When crtl lacks a function, a native x86-64 build resolves it from the host
glibc and the binary gets an ELF interpreter and NEEDED libc.so.6. The log
only warns that a header resolved from /usr/include. On a target with no
ld.so (Rainyday's initrd, any minimal image) the binary is "not found".
For an on-site or freestanding build that is the worst case: it compiles,
links and fails only when it runs.

Wanted: when the build is meant to be static (crtl), an unresolved libc
symbol should be a hard error naming the symbol and its header, or at least
opt-in to (a flag), not the default. Programs that really want the host
libc (Tk apps, two-binaries-not-a-runtime-fallback) must keep working: the
policy decides where that line sits, so this is a decision, not a patch.

The four that hit it are fixed by adding the headers
(feature-crtl-timerfd-and-fsuid); this ticket is the silent fallback.

## 2026-12-23 (pxx2): -static, the default kept

Owner decision DEFAULTED (poke: default and log it for the morning): the
dynamic fallback stays the default, so Tk programs and other programs that
want the host libc keep working, still with the warning. gcc's own
`-static` is the opt-in: with it, a libc name crtl does not define is an
error naming it, and no binary is written (CStaticOnly,
CWarnImplicitSystemImports). Test c_static_refuses_a_host_libc_symbol_fail.
For the morning: should on-site/freestanding recipes (Nodisx, Rainyday's
initrd) pass -static by default, or should pxx's default flip?
