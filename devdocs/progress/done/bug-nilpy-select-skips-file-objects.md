---
track: N
prio: 40
type: bug
status: done
---

# select.select skips file objects, so a Popen pipe is never ready

Found 2026-10-20 while probing for Vloot. `select.select([p.stdout], [], [], 2.0)`
returns an empty ready list immediately, even though the child writes within
the timeout. CPython reports the pipe as ready. `PySelectReady` (pylib.pas)
polls only integer entries and silently skips anything else, so a TPyFile (a
Popen pipe or an open() file) is never polled. It should take `fileno()` from
a TPyFile entry and return the original object in the ready list.
`select.select([p.stdout.fileno()], ...)` already works and matches CPython.

`os.read(fd, n)` and `os.set_blocking(fd, flag)` also don't exist ("undefined
variable (os)"), so the usual select-then-read loop can't be written yet.

## Fixed

`select.select` takes integers, file objects and anything with a `fileno()`
method, returns the entry that went in, and makes ONE poll over all three
lists (it used to wait the whole timeout on each entry in turn). `os.read`,
`os.write`, `os.close`, `os.pipe`, `os.set_blocking` and `os.get_blocking`
exist. Test: `test_nilpy_select_and_os_pipes`.

## Log
- 2026-12-23 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
