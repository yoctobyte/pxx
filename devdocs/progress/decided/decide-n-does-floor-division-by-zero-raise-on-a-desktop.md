---
slug: decide-n-does-floor-division-by-zero-raise-on-a-desktop
title: Does `//` or `%` by a run-time zero raise ZeroDivisionError in desktop Nil Python?
track: N
type: decide
prio: 60
status: decided
owner:
created: 2026-12-24
found-by: pxx-nilpy
tags: [nilpy, numbers]
blocked-by: []
summary: "`a // b` and `a % b` with a zero known only at run time stop the program with runtime error 200, which `except ZeroDivisionError` cannot catch. CPython raises. A tested patch is in the ticket; it waits for the owner."
---

Today, on a desktop, `7 // b` with `b = 0` at run time ends the program with
runtime error 200. `/`, `7 // 0` and most typed defs raise already, so a program
gets one answer or the other by the shape of its code.

The record points both ways:

- The owner, 2026-09-24: "return 0 on esp, keep RE 200 on desktop". It was about
  integer division in general and does not name Nil Python.
- `decided/decide-int-div-zero-behavior-unification.md` then says "Desktop NilPy
  keeps ZeroDivisionError". That is an agent's reading, not the owner's words.
- `docs/library/esp.md` says it waits for the owner.

**Proposed: raise, as CPython does.** Pascal and C keep runtime error 200, and the
ESP32 keeps answering 0. The cost is one comparison per promoted division.

The patch below was tried on x86-64 with 20 shapes (module level, typed and untyped
defs, `divmod`, `//=`, comprehensions, big ints, `eval`), and all matched CPython.
It is not landed. After it: remove the row in `docs/targets/nil-python.md`, and
update `docs/library/esp.md` and `docs/reference/known-issues.md`.

```diff
--- a/compiler/builtin/promocore.pas
+++ b/compiler/builtin/promocore.pas
@@ -113,6 +113,8 @@
   { NilPy's: arithmetic with None raises. Without it an empty Variant counts
     as 0, as in Pascal. }
   PXXNoneArithHook: TPXXNoneArith;
+  { NilPy's: a zero divisor raises. Without it the division traps. }
+  PXXZeroDivHook: procedure;
 
 implementation
 
@@ -1584,6 +1586,8 @@
 
 procedure PXXPromoDiv(dst, a, b: Pointer);
 begin
+  if (SlotTag(b) = PROMO_TAG_INLINE) and (SlotInt(b) = 0) and (PXXZeroDivHook <> nil) then
+    PXXZeroDivHook;
   { Low(Int64) div -1 is the one inline pair the HARDWARE refuses: the true
     quotient is 2^63, which does not fit the register, and x86 raises SIGFPE
     rather than wrapping. Sent to the bignum path, which represents it exactly.
@@ -1601,6 +1605,8 @@
 procedure PXXPromoMod(dst, a, b: Pointer);
 var q, r: TBig;
 begin
+  if (SlotTag(b) = PROMO_TAG_INLINE) and (SlotInt(b) = 0) and (PXXZeroDivHook <> nil) then
+    PXXZeroDivHook;
   { same trap as PXXPromoDiv — `mod` is the same hardware instruction, so
     Low(Int64) mod -1 raises SIGFPE even though the answer (0) fits fine }
   if (SlotTag(a) = PROMO_TAG_INLINE) and (SlotTag(b) = PROMO_TAG_INLINE) and
@@ -2239,6 +2245,9 @@
     PXXPromoVarArithTry := 1;
     Exit;
   end;
+  if ((op = 4) or (op = 5) or (op = 11) or (op = 12)) and (PXXZeroDivHook <> nil) and
+     VarIsInlineInt(b) and (PVarWord(VarPayloadAddr(b))^ = 0) then
+    PXXZeroDivHook;
   PXXPromoInit(@pa); PXXPromoInit(@pb); PXXPromoInit(@pr);
   PXXPromoFromVariant(@pa, a);
   PXXPromoFromVariant(@pb, b);
@@ -2445,6 +2454,8 @@
     ai, bi, qi: Int64;
     negA, negB: Boolean;
 begin
+  if (SlotTag(b) = PROMO_TAG_INLINE) and (SlotInt(b) = 0) and (PXXZeroDivHook <> nil) then
+    PXXZeroDivHook;
   { Low(Int64) div -1 traps in hardware — see PXXPromoDiv. The general path
     below routes through PXXPromoDiv/PXXPromoMod, which handle it. }
   if (SlotTag(a) = PROMO_TAG_INLINE) and (SlotTag(b) = PROMO_TAG_INLINE) and
@@ -2475,6 +2486,8 @@
     ai, bi, ri: Int64;
     negR, negB: Boolean;
 begin
+  if (SlotTag(b) = PROMO_TAG_INLINE) and (SlotInt(b) = 0) and (PXXZeroDivHook <> nil) then
+    PXXZeroDivHook;
   { same hardware trap as PXXPromoFloorDiv }
   if (SlotTag(a) = PROMO_TAG_INLINE) and (SlotTag(b) = PROMO_TAG_INLINE) and
      not ((SlotInt(a) = Low(Int64)) and (SlotInt(b) = -1)) then
--- a/compiler/builtin/pylib.pas
+++ b/compiler/builtin/pylib.pas
@@ -19207,6 +19207,11 @@
 end;
 {$IMPLICITEXCEPTIONS ON}
 
+procedure PyZeroDiv;
+begin
+  raise ZeroDivisionError.Create('division by zero');
+end;
+
 function pyfloordiv_i(a: Int64; b: Int64): Int64;
 var q, r: Int64;
 begin
@@ -37100,6 +37105,9 @@
 
 initialization
   PXXNoneArithHook := @PyNoneArith;
+  {$ifndef PXX_PLATFORM_ESP}
+  PXXZeroDivHook := @PyZeroDiv;
+  {$endif}
   { The instance finalizer, published for the WHOLE run rather than only while
     some container happens to have been built. Every other install site is a
     pylib/pyeval CONSTRUCTOR (pylist_new, pydict_new, pybound_new, ...), so a
```

## Decision

Owner, 2026-12-30: yes, `//`, `%`, `//=` and `%=` raise ZeroDivisionError on a
desktop. Pascal, C and the ESP32 stay as they are.

## Log
- 2026-12-30 — decided; this names the commit that carried the decision, which is not always the one that carried the change — commit PENDING-COMMIT.
