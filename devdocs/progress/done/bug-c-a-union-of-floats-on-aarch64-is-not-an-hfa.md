---
slug: bug-c-a-union-of-floats-on-aarch64-is-not-an-hfa
track: C
prio: 45
type: bug
status: done
created: 2026-12-30
summary: "aarch64: union { float a; float b; } was passed and returned in x registers instead of s/d registers."
---

# aarch64: a union of floats travels in float registers

AAPCS64 treats `union { float a; float b; }` like `struct { float a; }`: one float register.
The classifier counted the union's members (two) instead of what they span (one), failed its
size check and used an x register. Between pxx objects that agreed with itself; with a clang
or gcc object the value was lost and later arguments shifted. `union { float a; float b[2]; }`
is two registers.

Checked with random signatures against clang: 5 seeds of 120 functions, fixed and variadic,
in both directions. Test: `tools/c_objects_cross.sh`.
