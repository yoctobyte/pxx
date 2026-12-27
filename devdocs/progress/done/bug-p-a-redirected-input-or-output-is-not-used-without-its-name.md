---
summary: "Assign(Input, f); Reset(Input); ReadLn(x) read the console"
type: bug
prio: 60
track: P
---

# Assign(Input, f); Reset(Input); ReadLn(x) read the console

**Status: fixed 2026-12-27 (dupwt).** Silent: ReadLn(x), WriteLn(x) and Eof went by the console whatever Input and Output were. When the source opens or assigns one (StdRedirect, found by PasSysNameTok), a statement that names no file goes through the variable. Eoln, SeekEof and SeekEoln without a file were refused.
