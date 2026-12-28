---
summary: "Typed constants are data in x86-64, i386, aarch64 and arm32 objects too"
type: feature
prio: 40
track: A
---

# Typed constants are data in x86-64, i386, aarch64 and arm32 objects too

**Status: done 2026-12-28 (dupwt).** They were filled by code at the start of the program, about 40 KB of it with the runtime's own tables. ESP objects had this since 2026-10-12. Not for shared libraries, whose writer has no such relocation.
