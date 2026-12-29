---
track: N
prio: 40
type: feature
status: done
owner: ""
created: 2026-12-28
found-by: writing the tutorial "A small web server in Nil Python"
blocked-by: []
tags: [nilpy, diagnostics, first-impression]
summary: "A 57-line program that imports http.server prints 101 warnings and 32 notes, all about pxx's own library modules. The line number is given without the file, so they look like warnings about the user's program. Many are repeated, some nine times."
---

# Warnings about pxx's own library reach the user

Compile a program that only imports `http.server` (master a35c656680, compiler
003774ffde41):

```
pascal26:370: warning: Nil Python: no class declares a method or callable field .Thread() -- dispatching on the receiver at run time
pascal26:375: warning: Nil Python: no class declares a method or callable field .is_alive() -- dispatching on the receiver at run time
```

101 lines like these, for a program of 57 lines that is correct and runs. Three
things make it worse than noise:

- **No file name.** Line 370 is in `lib/rtl/mimic_socketserver.py`, or another
  library module; the message does not say so. A newcomer looks in their own file.
- **Repeated.** The same warning comes once for each class that inherits the
  method.
- **It hides a real one.** A warning about the user's own code is lost in it.

Wanted: a warning names its file; a warning inside `lib/` is not shown unless
asked for (an option, or the library's own tests); the same one is said once.
The `note: X -> mimic_X (shim, subset)` lines could then be one line.

## Log
- 2026-12-29 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.

## Resolution (batch 106)

A warning or note about a file under pxx's own library is left out unless
`--lib-warnings` is given; one about a user's module names the file and is said
once. The `X -> mimic_X` notes are one line. The program above: 133 lines before,
1 now. Rows `test_nilpy_libnotes`.
