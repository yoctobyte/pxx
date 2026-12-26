---
summary: "a fixed array given to `var a: array of T` lost what the callee wrote, through virtual, class virtual and interface calls and constructors"
type: bug
prio: 90
track: P
---

# a fixed array given to `var a: array of T` lost what the callee wrote, through virtual, class virtual and interface calls and constructors

**Status: fixed 2026-12-25 (dupwt).** Only direct and procvar calls ran the copy-out; the entries left behind could crash the compiler. IRCallThenCopyOut now covers every kind of call. Also a short string result beside such a copy-out crashed.
