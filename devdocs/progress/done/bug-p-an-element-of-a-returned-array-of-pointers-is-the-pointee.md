---
summary: "p := F[1], F a function returning an array of pointers, took the pointee or crashed"
type: bug
prio: 80
track: P
---

# p := F[1], F a function returning an array of pointers, took the pointee or crashed

**Status: fixed 2026-12-25 (dupwt).** The arm for a pointer result took the bracket. A member, ^ or [ may follow, and WriteLn of a PChar element writes its text.
