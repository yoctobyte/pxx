---
track: N
prio: 60
type: feature
status: done
summary: "print(x, file=f) with an ordinary file is a compile error, and contextlib.redirect_stdout / sys.stdout = <object> have nothing to redirect: print() writes to the descriptor directly"
---

# print() cannot be redirected to an object

`sys.stdout = None` silences the stream; any other object cannot be assigned.
`contextlib.redirect_stdout(io.StringIO())`, the usual way to capture output in
a test, needs print() and sys.stdout.write() to ask for the current stream and
call its `write` when that is not the real one.

contextlib has suppress, closing, nullcontext and contextmanager
(lib/rtl/mimic_contextlib.py); the two redirects belong there once this works.
Filed 2026-12-23.

## 2026-12-23: the same gap refuses print(x, file=f)

`print("a", file=f)` with f from open() is a compile error ("print file= expects
sys.stdout or sys.stderr", PyParsePrintFile), which is the commoner half.

One lowering answers both. PyParsePrint keeps its inline write for a program
that needs no more. It builds a call instead, `pyprint_to(args, sep, end, file)`
in pylib, when

- the print has a `file=` that is not one of the two streams written out, or
- the program names redirect_stdout / redirect_stderr, or assigns sys.stdout or
  sys.stderr something other than None (a token scan, once per program).

pyprint_to renders the arguments as pyprint_star does and calls `write` of the
file, or of the current stream when it is None. sys.stdout as a value and
sys.stdout.write ask for the current stream under the same condition.

## 2026-12-23: done, as designed

PyPrintNeedsCall decides, PyParsePrintCall builds the call, pyprint_to (pyeval)
writes. The same call takes what print also refused: sep= and end= that are no
literal, `*xs` with a sep, arguments after `*xs`. A program's own object gets
the pieces one write at a time, as from CPython.

Limit: the scan (PyNoteStreamsMove) holds for the file it finds the redirection
in and the files read after it. A module whose file was read before the first
redirecting one keeps the inline write, and its output is not caught. The main
program is read first, so a redirection there reaches every module.

Tests: test_nilpy_print_to_a_file, test_nilpy_redirect_stdout.

## Log
- 2026-12-23 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
