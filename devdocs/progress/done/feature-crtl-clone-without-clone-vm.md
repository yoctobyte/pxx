---
slug: feature-crtl-clone-without-clone-vm
track: C
prio: 45
type: feature
status: done
owner: claude-dupwt
created: 2026-12-04
closed: 2026-12-04
found-by: claude-dupwt, systemd 259 census tail (basic/process-util.c safe_clone)
tags: [crtl, systemd, process]
summary: "clone(fn, stack, flags, arg) for a child in its own address space: raw SYS_clone with the stack left 0 (CoW copy, like fork), the child runs fn(arg) and _exits with it. CLONE_VM / SETTLS / *SETTID / CLEARTID fail with EINVAL; they need a per-arch trampoline."
---

# crtl: clone() without CLONE_VM

systemd's safe_clone() asserts the flags have no CLONE_VM, SETTLS, or
SETTID/CLEARTID flag. Without them the child is a CoW copy, so it can keep
running on its copy of the caller's stack, and no assembly is needed.
Anything else is refused (EINVAL), not run wrongly.

Row c_clone26: the result arrives as the exit status, and the child's write
stays in the child (gcc-identical). The CLONE_VM refusal line is pxx-only.
