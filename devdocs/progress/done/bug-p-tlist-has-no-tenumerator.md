---
summary: "TList<T>.TEnumerator as a type was refused"
type: bug
prio: 45
track: P
---

# TList<T>.TEnumerator as a type was refused

**Status: fixed 2026-12-25 (dupwt).** TList, TQueue and TStack have it, with their own GetEnumerator. TPersistent.Assign(nil) raises EConvertError.
