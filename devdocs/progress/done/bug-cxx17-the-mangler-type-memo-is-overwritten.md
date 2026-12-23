---
title: "C++17: the mangler's type memo (CxbTypeMemo) is overwritten early in mangling"
status: done
priority: 95
area: cxx17-frontend
created: 2026-12-23
---

Row cpp17/injected_name_alias_and_value_pattern_expansion fails with
`stray token at top level (not a declaration): 'PT_S2_S2_RSaIT0_E'`. The
lowered C (`--cxx17 --dump-cpp`) names the function
`_ZSt14__relocate_a_1IiiE?PT_S2_S2_RSaIT0_E`: its return type,
`__enable_if_t<__is_bitwise_relocatable<_Tp>::value, _Tp*>`, mangled as `?`.
g++: `_ZSt14__relocate_a_1IiiENSt9enable_ifIXsrSt24__is_bitwise_relocatableIT_vE5valueEPS2_E4typeES4_S4_S4_RSaIT0_E`.

The `?` is not a mangling gap. Since 001a60d34a an alias template with
dependent arguments is mangled as what it denotes (CxbAliasExpansion), here
`typename std::enable_if<...>::type`, a type made by substitution. Its
CxbTypeMemo entry holds garbage (187802 with CxaTN = 154), so CxbType
returns a Cxa type of kind -1 and CxaMType writes `?` without setting
CxbErr (cxx_abi.inc, the else arm of CxaMType), so the emitter keeps the
name.

The memo is broken long before that: a probe in CxbGrow (patch
/data/tmp/nj-red/fl/inj-dbg2.patch) shows Length(CxbTypeMemo) change with no
SetLength, 20055 -> 81604398679 (0x13_00000057) at the 113th CxbGrow call
(CxaTN = 21), then -> 90194333271 (0x15_00000057) at call 130 (CxaTN = 23).
The high half is CxaTN - 2 both times: a write indexed by a new Cxa type,
past the end of some array, lands on the memo's length word. It happens
with the alias expansion switched off too (then the test compiles by luck:
the garbage memo reads happen to miss). Every per-type array of cxx_abi.inc
grows together in CxaTyNew, so the overflowing array is elsewhere.

Reproduce: the row's flags (seven's cx17row.py), on the test above; the
probe prints `PXXDBG memolen changed`. Next step: find what runs between
CxbGrow calls 112 and 113 (a counter on the Cxa*/Cxb* writers), or check the
emitter's arrays indexed by a Cxa type id.

Ruled out (2026-12-23): CxaListSet never writes outside its list (bound
check, patch /data/tmp/nj-red/fl/inj-dbg3.patch); the bridge's other memo
writes (CxbDeclMemo in CxbDeclName, CxbLocalMemo in CxbScopeName) grow
first. The three memos are allocated next to each other, so the length
word read is likely the block right after CxbDeclMemo or CxbLocalMemo.
Note 20055 = $4E57 and the garbage keeps its low byte $57.

Small cases mangle like g++ (enable_if_t of a value member, with a
defaulted parameter, inherited from a base, in a namespace):
/data/tmp/nj-red/fl/ei.cpp and ei2.cpp.

## Fixed 2026-12-23 (claude-pxx)

A gdb hardware watchpoint on the memo's length word (debug build with
--map, ASLR off) stopped in CxbType at `CxbTypeMemo[t] := r` with t = -1:
CxbType was called with no type, and the store to slot -1 is the upper
half of the length word. CxbType now refuses t < 0 (CxbErr, so the
emitter keeps its local name). The row mangles as g++ again:
_ZSt14__relocate_a_1IiiENSt9enable_ifIXsrSt24__is_bitwise_relocatableIT_vE5valueEPS2_E4typeES4_S4_S4_RSaIT0_E.
Which caller passes -1 is not chased.
