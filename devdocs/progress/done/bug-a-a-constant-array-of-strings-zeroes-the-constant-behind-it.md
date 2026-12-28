---
summary: "On 32-bit targets a constant array of strings zeroed the first four bytes of the constant behind it"
type: bug
prio: 85
track: A
---

# On 32-bit targets a constant array of strings zeroed the first four bytes of the constant behind it

**Status: done 2026-12-28 (dupwt).** The addresses of the strings are written when the file is, eight bytes each; the slots of such an array are four wide there. The one behind the last element belonged to the next constant. Found by comparing an object's output on i386; every released compiler has it. The ELF writers now write the target's own width (PatchDataPtr). wasm32 was right.
