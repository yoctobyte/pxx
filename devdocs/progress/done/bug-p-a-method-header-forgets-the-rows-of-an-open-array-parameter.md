---
summary: "`array of <named array>` in a method header lost the row"
type: bug
prio: 75
track: P
---

# `array of <named array>` in a method header lost the row

**Status: fixed 2026-12-25 (dupwt).** Class, interface, record and procedural-type headers read only the base element; the implementation header repaired it. Abstract and interface methods, procedural types and calls before the body got the wrong stride. All five headers share ParseOpenArrayElem now. A const open array of records in a record method was declared by reference and never met its body.
