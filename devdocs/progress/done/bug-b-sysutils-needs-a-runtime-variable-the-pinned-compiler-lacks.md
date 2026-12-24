---
summary: "with the pinned compiler no program that uses sysutils compiled: undefined variable PXXIoErrorCode"
type: bug
prio: 90
track: B
---

# With the pinned compiler no program that uses sysutils compiled

**Status: fixed 2026-12-24 (dupwt).** Mine, since 8d584f85f3: lib/rtl/sysutils.pas
and textfile.pas used `PXXIoErrorCode`, declared in compiler/builtin/builtinheap.pas.
A pinned compiler brings its own builtinheap, so the units in lib/rtl may only use
what that one has. The variable is set and read by lib units alone and now lives
in platform.pas. Found by the session on seven.

Check: a program that uses sysutils and classes, and catches an EInOutError,
compiled with stable_linux_amd64/default/pinned and with a fresh compiler.
