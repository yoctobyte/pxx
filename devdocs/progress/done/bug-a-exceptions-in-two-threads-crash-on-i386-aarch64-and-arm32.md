---
track: A
prio: 45
type: bug
blocked-by: []
summary: "The exception chain (BSS_EXC_TOP and its siblings) is per thread on x86-64 only; on i386, aarch64 and arm32 two threads that raise crash"
status: done
---

# Exceptions in two threads crash on i386, aarch64 and arm32

`StatusSlotTlsIndex` (compiler/exception_emit.inc) gives the exception slots a
place in the thread block for x86-64 alone. On the other `--threadsafe` targets
every thread pushes its frames on one chain, so a raise in one thread unwinds
into another's stack.

```python
import threading
res = [0, 0, 0, 0]
def f(i):
    c = 0
    for j in range(20000):
        try:
            if j % 2 == 0: raise ValueError("x")
            c += 1
        except ValueError: c += 1
    res[i] = c
ts = [threading.Thread(target=f, args=(i,)) for i in range(4)]
for t in ts: t.start()
for t in ts: t.join()
print(res)
```

Measured 2026-12-26 on master b8fc921e55 with `--threadsafe --target=T
--platform=posix`: x86-64 prints `[20000, 20000, 20000, 20000]`; i386 dies with
"Unhandled exception: ValueError: x"; aarch64 and arm32 segfault (qemu).

[[bug-a-the-exception-shadow-chain-is-process-wide-so-two-threads-crash]] fixed
the x86-64 half.

Seen on the way: `@x` of a `threadvar` in pylib gave two running threads the
same address on aarch64 and arm32 (a list lock keyed on it let both in), while
a threadvar of a program is right there. Not looked into further; pylib uses
the kernel's thread id on those targets.

## Gate

The program above on all four targets, and
test/test_nilpy_containers_shared_by_threads.npy on i386, aarch64 and arm32.

## Log
- 2027-01-01 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
