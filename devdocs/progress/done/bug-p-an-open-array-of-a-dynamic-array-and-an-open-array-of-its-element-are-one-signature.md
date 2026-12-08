---
track: P
prio: 50
type: bug
blocked-by: []
summary: "`P(a: array of LongInt)` and `P(a: array of TLA)` (TLA = array of LongInt) were ONE overload: an open array's element kind is LongInt either way and FindProcOverloadRec never read ProcParamElemDynDepth, so pxx warned `duplicate definition`, the later body won, and every call ran it. FIXED in four places, each needed (measured one at a time): the registration arm splits the rows; the element-list argument is re-stamped from the chosen overload (it was parsed with the first candidate's element shape); a `[...]` list ranks by whether its elements are dynamic arrays; a named dynamic array of depth d is compatible with an open array only when its element depth is d-1 (fpc refuses the crossed pairings); and Phase 1c's kind-equality arm now also asks MatchParamExact, because it bound `P(m)` to the first candidate on the bare kind. Test: test_open_array_of_dynarray_overload (both declaration orders, element lists, named args, sets), byte-identical to fpc 3.2.2."
status: done
owner: claude-pxx
created: 2026-12-08
---

# An open array of a dynamic array and an open array of its element are one signature

Found bisecting tarrconstr5, which declares `CheckLongInt(aActual, aExpected:
array of LongInt)` and `CheckLongInt(aActual, aExpected: array of
TLongIntArray)`, and the same pair for sets. pxx warned at the second:

    warning: duplicate definition of 'CheckLongInt' with the same parameter
    types; the later body wins

Reduced:

    type TLA = array of LongInt;
    procedure P(a: array of LongInt); begin writeln('flat ', Length(a)); end;
    procedure P(a: array of TLA); begin writeln('nested ', Length(a)); end;
    ...
    P([1, 2]);  P([x, y]);

fpc: `flat 2` / `nested 2`. pxx: one row, the nested body for both. Since
7cc3d7d9e7 the flat call is refused at compile time (`cannot assign Integer to
a dynamic array`) rather than storing 1 as a handle.

## What it took, and why each piece

Each was added and measured on its own; every one left a row wrong without the
next.

1. **Registration** (symtab.inc, FindProcOverloadRec): the SIXTH arm of the
   one shape -- (0, N) split on ProcParamElemDynDepth with the same IsArray
   guards as the dyn-depth arm above it. New `pelemdyn` argument; the
   class-method declaration path does not track element depth and passes `[]`
   (guarded by Length), which keeps its old answer.
2. **The element list's shape** (pasparser_lval.inc, RetagSetLitArgsForProc):
   TryParseBracketArgForSlot builds the AN_ARRAY_CTOR BEFORE overload
   resolution, from the first candidate visible, so `[x, y]` was a list of
   LongInts whichever overload won. After resolution the ASTSOffset encoding
   is re-stamped from the chosen routine when both shapes are scalar-or-dynamic
   (fixed rows, > 0, parse differently and are left alone).
3. **Ranking an element list** (MatchArgListElemDyn, filled beside
   MatchArgOpenCtor; exact-phase arm in MatchParamExact): +1 when the first
   element is a dynamic-array value, -1 when it is a literal, 0 otherwise.
4. **A named dynamic array** (MatchParamCompatible): depth d fits an open array
   only when the element depth is d-1. fpc refuses the crossed pairings, so this
   is a refusal, not a ranking. Certainty discipline: MatchArgDynDepth is
   positive only for a symbol or call that records its depth.
5. **Phase 1c** (MatchProcCall, "a Char argument prefers a string parameter"):
   its kind-equality arm accepted any candidate whose kind equalled the
   argument's, so after the exact phase correctly turned down both candidates
   for `P(m)`, Phase 1c took the first on `LongInt = LongInt` -- and the
   compatible phases, where (4) lives, never ran. The arm now also asks
   MatchParamExact. That applies to every refinement the exact phase knows
   (record and alias identity, string width, dyn depth), not only this one:
   a candidate the exact phase refused on a refinement no longer wins 1c on the
   bare kind.

## Test

test/test_open_array_of_dynarray_overload.pas, both declaration orders (an
exact-phase tie resolves by declaration order, so one order alone can look
fixed), element lists, named arguments of both depths, and the set twin.
.expected is fpc 3.2.2's output.

## Not this ticket

tarrconstr5 still stops, now further on: `sa3: specialize TArray<TSet>;` in a
VAR section (bug-p-specialize-tarray-of-a-program-type-in-a-var-section-is-an-unknown-type).

## Residual fixed 2026-12-08: Phase 1c2 had the same bare-kind arm

`CheckLongInt(laa1, [la1, la2])` (laa1 two levels deep, two parameters) still
bound the `array of LongInt` overload. Phase 1c2 ("an integer-valued argument
prefers an integer parameter") accepts the other arguments on "matching
exactly", which it spelled as kind equality -- so after MatchParamCompatible
had refused laa1 for that overload, the arm took it on `LongInt = LongInt`
because the second argument was int-valued. It now asks MatchParamExact, as
Phase 1c's twin arm does. Reached only with two or more parameters, which is
why the single-parameter test did not catch it; tarrconstr5 did.
