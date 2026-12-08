---
track: A
prio: 50
type: bug
blocked-by: []
summary: "`sa := [[One], [Two, Three]]` for `sa: array of TSet` (TSet = set of an enum) compiles and SEGFAULTS; fpc 3.2.2 prints `2 TRUE` for `writeln(Length(sa), ' ', Two in sa[1])`. A silent crash, no diagnostic. Measured 2026-12-08 on master. Element-by-element (`SetLength(sa, 2); sa[0] := [One]; ...`) works."
status: backlog
owner: ""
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
