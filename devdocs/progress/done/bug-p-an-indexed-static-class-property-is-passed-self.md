---
summary: "An indexed class property with a static accessor, used bare inside a method, passed Self as well"
type: bug
prio: 50
track: P
---

# An indexed class property with a static accessor, used bare inside a method, passed Self as well

**Status: done 2026-12-28 (dupwt).** i386, arm32 and riscv32 refused it with an argument count mismatch; x86-64 happened to work.
