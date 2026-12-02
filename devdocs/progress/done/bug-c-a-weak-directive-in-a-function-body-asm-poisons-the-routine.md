---
title: "C: a `.weak` asm statement inside a function body poisoned the routine"
status: done
owner: claude-dupwt
prio: 80
area: cfront
---

FreeBSD's linker sets (sys/linker_set.h) put `__asm__(".weak __start_set_X")`
beside every entry. SYSCTL_* and FAIL_POINT expand those INSIDE function
bodies. The x86-64 AT&T encoder in pxx has no `.weak`, so the routine was
poisoned and the first call to it refused the compile:
"cannot call sysctl_load_tunable_by_oid_locked: its inline asm uses
".weak"". That kept kern_sysctl.c, a LinuxKPI kernel.a object, out of a
pxx-built drmhost.

Fix (cparser.inc, ParseCStatementAST's asm arm, CAsmOnlySymbolBinds): a basic
asm statement with no operands whose every line is `.weak|.globl|.global NAME`
is a symbol bind and no code. Its `.weak` names are recorded as the file-scope
asm reader records them (CFsaBindName, kind 2), and the statement becomes an
empty block. Any other template goes to the encoder as before.

The weak undefined symbol itself comes from SET_DECLARE's
`extern ... __weak_symbol` declaration. kern_sysctl.o now shows
`w __start_set_sysctl_set` / `w __stop_set_sysctl_set`, as gcc's does.
Test row c_wkasm26 (gcc's output).
