---
track: A
prio: 50
type: bug
blocked-by: []
summary: "`sa := [[One], [Two, Three]]` for `sa: array of TSet` (TSet = set of an enum) compiles and SEGFAULTS; fpc 3.2.2 prints `2 TRUE` for `writeln(Length(sa), ' ', Two in sa[1])`. A silent crash, no diagnostic. Measured 2026-12-08 on master. Element-by-element (`SetLength(sa, 2); sa[0] := [One]; ...`) works."
status: done
owner: claude-pxx
created: 2026-12-08
---

# A nested set literal assigned to a dynamic array of sets segfaults

    program sap;
    {$mode objfpc}
    type TSet = set of (One, Two, Three); TSetArray = array of TSet;
    var sa: TSetArray;
    begin
      sa := [[One], [Two, Three]];
      writeln(Length(sa), ' ', Two in sa[1]);
    end.

fpc 3.2.2: `2 TRUE`. pxx: compiles, SIGSEGV.

Likely the set-literal retag (RetagSetLitAsArrayCtor / SetLitElemsArePlain):
the outer `[...]` is a dynamic-array constructor and its elements are SET
values, which are themselves written as `[...]`; the retag's nested-row
recursion treats an inner set literal as a row of a deeper array when the
element type is a set. Not confirmed -- found while writing
test_open_array_of_dynarray_overload, which builds its set array element by
element instead.

## Fixed 2026-12-08 (claude-pxx) -- four defects, and tarrconstr5 passes

The guess above was wrong: the retag was fine. gdb put the crash on a 32-byte
`rep movsb` into address 0 -- the WHOLE assignment `sa := <temp>`, not an
element. Fixing that exposed three more on the same road, each measured
against fpc 3.2.2 and each present on master:

1. **ir.inc, AN_ASSIGN set-copy arm.** A whole dynamic array of sets carries
   its ELEMENT kind, tySet, so `sa := [s1, s2]` (even with set VARIABLES, no
   nested literal at all) took IR_SET_COPY and copied 32 bytes from the
   constructor's handle into the address `sa` held: nil. The arm now requires
   dyn depth 0 on the destination; a dyn-array destination is a handle store.
2. **ir.inc, AN_ARRAY_CTOR element loop.** An element that is itself a `[...]`
   list, for an element that is a dynamic array (`P([[1, 2], [3]])` against
   `P(a: array of TLA)`), was retagged by the element AN_ASSIGN from the
   slot's kind -- tyPointer, set for the handle store -- so each row was an
   array of pointers and `a[0][1]` printed 0 (fpc: 2). Retagged in the loop
   now, from the constructor's own element kind and depth.
3. **ir.inc, AN_INDEX value read.** "A set value IS its address" applied to
   `saa[1]` of an array of arrays of sets, which is a HANDLE carrying the base
   kind: `F(saa[1])` and `sa := saa[1]` read the slot's address as the handle
   (Length 0, or garbage; master segfaulted). Now only at dyn depth 0.
4. **symtab.inc / pasparser_call.inc, overload ranking.** With `P(a: array of
   LongInt)` also declared, `P([[1, 2], [3]])` bound it by declaration order:
   MatchArgListElemDyn treated a nested `[...]` element as unknown. It is now
   2 -- "a row or a set value, never a plain scalar" -- and rules out only an
   open array of plain scalars (not sets, not fixed rows).
   (bug-p-an-open-array-of-a-dynamic-array-and-an-open-array-of-its-element-are-one-signature's family.)

Test: test/test_nested_element_lists_into_dynamic_arrays.pas, every shape
above plus tarrconstr5's CheckSet pair; .expected is fpc 3.2.2's.

tarrconstr5 PASSES (`ok`, exit 0, identical to fpc) and is removed from
test/pascal-conformance/pxx.skip; `--only 'tarrconstr*'` reports 7 pass,
0 fail, 1 skip (tarrconstr2, wontfix).
