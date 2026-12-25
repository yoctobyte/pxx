---
summary: "A class property with a method accessor was undefined in a class method"
type: bug
prio: 60
track: P
---

# A class property with a method accessor was undefined in a class method

**Status: fixed 2026-12-25 (dupwt).** Without a Self only a class var accessor was looked for. The qualified
spelling and the bare one share ParseClassPropAccess.
