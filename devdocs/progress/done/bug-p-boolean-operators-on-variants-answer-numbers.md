---
summary: "v and w, v or w, v xor w of two Boolean Variants gave a number, and not v was always a Boolean, also of a number"
type: bug
prio: 55
track: P
---

# v and w, v or w, v xor w of two Boolean Variants gave a number, and not v was always a Boolean, also of a number

**Status: fixed 2026-12-25 (dupwt).** The result keeps the Boolean tag; not v is typed Variant and answered by PXXVarNot.
