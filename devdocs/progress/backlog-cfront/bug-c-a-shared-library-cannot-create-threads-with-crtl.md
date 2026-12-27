---
summary: "pthread_create in a --shared --threadsafe library returns EAGAIN"
type: bug
prio: 25
track: C
---

The library has its own crtl and no per-thread block: the host process set up gs for nobody. The compiler warns. With --system-libs it works. Same at 1c111634b8.
