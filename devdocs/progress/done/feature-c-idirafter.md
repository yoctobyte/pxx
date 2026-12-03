---
title: "C: gcc's -idirafter DIR"
status: done
owner: claude-dupwt
prio: 60
area: cfront
---

Rainyday's drivers/gpu builds host/istolen.c with
`-idirafter $(FREEBSD)` so that FreeBSD's x86/pci/pci_early_quirks.h is found
while sys/'s own sys/types.h & co do not shadow the C library's. pxx had no
-idirafter. The census replay could only turn it into a trailing -I, which
is still searched before pxx's crtl headers, and machine/endian.h then
resolved into FreeBSD's tree.

Now `-idirafter DIR` and `-idirafterDIR` collect roots that
AddDefaultCIncludeDirs appends after pxx's crtl/include. They are also
appended under -nostdinc, as gcc does. They sit above the host /usr/include
fallback (tier 4), where gcc would put them below the system dirs. In pxx
that fallback is only reached when crtl has no such header.

istolen.c now compiles with pxx. rainyday's istolentest built from pxx
objects prints the same as the gcc build ("istolentest: ok"). Row
c_idaft26: a root whose bogus stdint.h must lose to crtl's, and whose
extra/quirks.h must still be found. With -I in place of -idirafter, the
same source hits the #error.
