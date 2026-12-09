---
slug: feature-cpp17-mangling-of-folds-new-and-braced-initializers
track: C
prio: 10
type: feature
blocked-by: []
created: 2026-12-09
owner: pxx
summary: "C++17 workstream B: more of the expression grammar in mangled signatures. Fold expressions (fl fr fL fR), new / new[] with initializers (nw na pi il), delete (dl da), throw (tw tr), T{...} (tl) and bare braced lists (il), assignment operators, the comma operator, alignof (at az), noexcept (nx), floating literals (IEEE bits in hex) and decltype((e)), which is DT. Also fixes how functional casts T(args) are read: the parser keeps their operands as kids. Binary left folds (I op ... op E), which the parser keeps in source order, now instantiate correctly. Row cxx_dependent_mangle grows to 44 symbols equal to g++'s."
status: done
---

# Mangling of folds, new and braced initializers

Follows feature-cpp17-mangling-of-pack-and-operator-expressions.

## cxx_abi.inc

New expression kinds: `cxxeFold` (fl / fr with one operand, fL / fR with both in source order), `cxxeNew` (nw / na, placement, `_`, type, then `pi ... E` or `il ... E`, or a bare `E` without an initializer: the initializer's E ends the expression), `cxxeDelete` (dl / da), `cxxeThrow` (tw / tr), `cxxeBraced` (tl <type> ... E, il ... E), `cxxeAlignofT` (at), `cxxeAlignofE` (az), `cxxeNoexcept` (nx) and `cxxeFloatLit` (L <type> <hex> E). A decltype type with CxaTCode 'T' is always DT (a parenthesized operand).

## cxx_abi_bridge.inc

- **Folds.** The parser gives `( I op ... op E )` and `( E op ... op I )` the same shape (A, B in source order, CtNIVal 0). `CxbMentionsPack` decides which side holds the pack: A gives fR, otherwise fL.
- **new.** A literal array bound makes the type A<n>_; the placement comes from the cnkCall in CtNList; the initializer from the kids.
- **Functional casts.** `T(args)` and `T{args}` keep their operands as kids, not in A. One kid that is a braced list gives tl, otherwise cv (cv T_ _ ... E for none or several).
- **The parenthesized marker** (cnkComma with A = -1) is skipped, and around a decltype operand it forces DT.
- `cnkAssign`, `cnkComma`, `cnkAlignof`, `cnkNoexcept` and `cnkFloatLit` are handled. `CxbFloatHex` computes the IEEE bits arithmetically: normal numbers and zero, a double as 16 digits, a float as 8.

## cxx_template.inc

`CxiNode` instantiated `( I op ... op E )` with I as the pack side. When A has no pack and B does, the fold is now unrolled left to right from I.

## Test

- `cxx_dependent_mangle`: k1 to k20, all equal to g++'s symbols. Examples: `_Z2k4IJiiEEDTfLplLi0Efp_EDpT_`, `_Z2k5IiEDTnw_T_pifp_EES0_`, `_Z2k9IiEDTtl1Pfp_fp_EET_`, `_Z3k10IiEDTna_A3_T_EES0_`, `_Z3k18IiEDTfp_ET_` (decltype((t))), `_Z3k19IiEDTplfp_Ld3ff8000000000000EET_`. The count is 44.
- `cxx_instantiate`: `lsum<int, long>` with `(1 - ... - a)` gives `(1 - a#0) - a#1`.

Built with fpc and pxx; every template and ABI row is unchanged otherwise. pxx refused a parameter named `single` (filed as bug-a-a-parameter-named-like-a-builtin-type-is-refused); it is called `isFloat`.

Still not mangled: fL parameters of enclosing functions, a resolved non-template function name (L_Z...E), new with a dependent array bound, lambdas in signatures.
