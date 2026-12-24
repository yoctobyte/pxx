---
summary: "Methods of classes a program never names stayed in on aarch64 and arm32"
type: bug
prio: 50
track: A
---

# Methods of classes a program never names stayed in on aarch64 and arm32

**Status: fixed 2026-12-24 (dupwt).** The per-class dead-code roots were on for the other ELF targets only. Both backends record every data address in Fixups and GlobFix, the tables the rule reads, so it holds there too. With the RTTI and Format changes of the same day, StrToInt on aarch64: code 162636 -> 42168 bytes. 154 class tests give the same output on both under qemu.
