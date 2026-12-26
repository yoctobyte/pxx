---
summary: "Format had no percent p, no capital letters, and gave 0 or nothing for a missing or unusable argument where fpc raises EConvertError"
type: bug
prio: 50
track: P
---

# Format had no percent p, no capital letters, and gave 0 or nothing for a missing or unusable argument where fpc raises EConvertError

**Status: fixed 2026-12-25 (dupwt).** FmtCheckArg. A number for percent s, an integer for percent f and a Char for percent d are still accepted.
