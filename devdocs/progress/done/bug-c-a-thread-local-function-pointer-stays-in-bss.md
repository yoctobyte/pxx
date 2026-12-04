---
title: "C: an uninitialised __thread function pointer in an object stayed in .bss; --shared-runtime --threadsafe links failed"
status: done
owner: claude-dupwt
prio: 80
area: cfront
created: 2026-12-04
found-by: nodisx gpu-radeon on-site build (pxx --link --shared-runtime --threadsafe of drmhost)
---

`static __thread int (*fp)(...)` with no initialiser, compiled --emit-obj on
x86-64, is ELF TLS and is referenced local-exec, which needs the variable in
its .tdata.<name> section. The function-pointer declarator path of
ParseCGlobalVarDecl applied the section but placed the global in data only
for arrays or initialisers (the main path also does it when the section
placed it: gSecPlace), so it stayed in .bss and the object writer refused:
"--emit-obj: internal: a local-exec __thread variable is not in .tdata".

crtl's ftw.c (feature-crtl-ftw-clone-args-sigsys) has exactly that
declaration, so building the shared runtime (all of crtl) failed, and with
it EVERY `--link --shared-runtime --threadsafe`: the nodisx GPU recipe's
host side. The fp path now records gSecPlace and places as the main path.

Test: row c_tlfp26 (test/c_thread_local_function_pointer_object.c),
--emit-obj + pxx --link, a per-thread copy checked against gcc.
