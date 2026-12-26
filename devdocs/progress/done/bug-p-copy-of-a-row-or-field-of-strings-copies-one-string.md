---
summary: "b := Copy(r.A, 0, 2), r.A an array of string, crashed or gave empty strings when SysUtils was used; Concat(r.A, r.A) too"
type: bug
prio: 95
track: P
---

# b := Copy(r.A, 0, 2), r.A an array of string, crashed or gave empty strings when SysUtils was used; Concat(r.A, r.A) too

**Status: fixed 2026-12-25 (dupwt).** An array node says the kind of its element, so SysUtils string Copy and Concat fitted. An array now never goes to them.
