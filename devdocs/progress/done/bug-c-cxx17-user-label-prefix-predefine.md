---
title: "C++17: __USER_LABEL_PREFIX__ was not predefined, so glibc redirects bound to a mangled label"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

glibc's __REDIRECT builds asm labels with __ASMNAME, which stringizes
__USER_LABEL_PREFIX__. g++ predefines it as empty, but the C++17 predefs file
did not. Under _GNU_SOURCE (gcc's build), strtoul therefore bound to
`__USER_LABEL_PREFIX____isoc23_strtoul`, undefined at the cc1 link. It is now
defined, empty, in tools/cxx/gxx15-cxx17-predefs.h. Plain C keeps its own
predefines. Test: cpp17/glibc_redirect_user_label_prefix.
