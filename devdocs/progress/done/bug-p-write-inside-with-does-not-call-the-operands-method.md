---
summary: "with Stream do Write(x, 4) printed x on the console"
type: bug
prio: 90
track: P
---

# with Stream do Write(x, 4) printed x on the console

**Status: fixed 2026-12-27 (dupwt).** Read, Write, ReadLn and WriteLn are tokens; WithNamesIOHere makes a name of them.
