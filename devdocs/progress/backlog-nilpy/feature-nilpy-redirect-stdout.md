---
track: N
prio: 35
type: feature
status: backlog
summary: "contextlib.redirect_stdout / redirect_stderr, and sys.stdout = <object>: print() writes to the process's stream directly, so there is nothing to redirect"
---

# print() cannot be redirected to an object

`sys.stdout = None` silences the stream; any other object cannot be assigned.
`contextlib.redirect_stdout(io.StringIO())`, the usual way to capture output in
a test, needs print() and sys.stdout.write() to ask for the current stream and
call its `write` when that is not the real one.

contextlib has suppress, closing, nullcontext and contextmanager
(lib/rtl/mimic_contextlib.py); the two redirects belong there once this works.
Filed 2026-12-23.
