---
slug: bug-a-a-pascal-shared-library-that-starts-threads-crashes
track: A
prio: 30
type: bug
status: backlog
found: 2027-01-01
owner: unassigned
summary: "`--threadsafe --shared` with `uses palthread`: an exported function that calls PalThreadCreate/PalThreadJoin from a gcc main dies with SIGSEGV. No diagnostic at compile time."
---

A library whose `go` starts 20 threads one after the other (each GetMem/FreeMem
and Inc of a global), called from a C main built by gcc: signal 11, with
17a0b79698 and with the heap magazine drain alike. `--shared` has no entry
point, so nothing installs the main thread's TLS block (TlsMainInstalled is
False); `threadvar` is refused there for that reason, palthread is not.
Where it crashes was not looked at.
