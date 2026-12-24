---
summary: "One reachable class kept the methods of every class"
type: bug
prio: 50
track: A
---

# One reachable class kept the methods of every class

**Status: fixed 2026-12-24 (dupwt).** Class method slots were roots for all classes or for none. They are now roots per class: a class counts once live code, or data that can make an instance, refers to it. A SysUtils hello went from 65.5 KB to 52.8 KB of code, an unused class from 22.5 KB to 10 KB, an ESP object from 66.8 KB to 57.5 KB. On for x86-64, i386, riscv32 and xtensa; aarch64 and arm32 keep the old rule until their data references are checked. Test: test/test_dce_keeps_methods_reached_by_data.pas.
