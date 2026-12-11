---
title: "C++17: an unsigned bit-field narrower than int did not promote to int"
status: done
owner: claude-dupwt
area: cxx17-frontend
created: 2026-12-11
summary: "FIXED 2026-12-11. Sema ran the usual arithmetic conversions on a bit-field's declared type, so `int m = -1; m < p.bi` with `unsigned bi : 16` compared unsigned and `p.f - 2` (unsigned f : 1) gave 4294967295. [conv.prom]/5: a bit-field narrower than int promotes to int; a 32-bit one is int or unsigned by its sign; a wider one keeps its type (CxsArithT, used by binary, unary, shift, compound-assign and conditional operands). Found by pxx2 building SQLite with the pxx-built cc1: ipa_param_adjustments::get_max_base_index (`max_index < apm->base_index`, base_index : 16) always returned -1, so ipcp_update_vr dropped every value range on .constprop/.isra clones and 9 functions of shell.c differed from vanilla. Test test/cpp17/narrow_bit_field_promotes_to_int.cpp (g++ and new: 1 1 -1 -1 1 1 -1 -1 1 -2; old: 0 0 4294967295 ... 0 -2)."
---

# A narrow unsigned bit-field did not promote to int

```cpp
struct P { unsigned bi : 16; unsigned f : 1; };
int m = -1;
m < p.bi        // g++: signed compare, 1 for bi = 0; pxx: 0
p.f - 2         // g++: int -1; pxx: unsigned 4294967295
```

The frontend lowers C++ to C with explicit casts after the usual
arithmetic conversions, so the C stage's own (correct) bit-field
promotion never got a say: sema had already cast both operands to
`unsigned`. CxsArithT now gives the type a bit-field operand takes part
in arithmetic with, per [conv.prom]/5.

Effect in gcc: get_updated_indices yielded an empty vector for every
clone (18 of 18 in sqlite's shell.c, vanilla 1-4), 88 vs 107 "Setting
value range" in the 087i.cp dump.
