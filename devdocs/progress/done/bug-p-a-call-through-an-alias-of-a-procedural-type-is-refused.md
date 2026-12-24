# A call through an alias of a procedural type is refused

`type TCmp = function (a, b: Pointer): Integer; TC2 = TCmp;` and then a
call through a `TC2` parameter, variable, field or `of object` event:
pxx stops with `expected ')' before '('` (the pin and master alike). fpc
accepts it. The original type, used directly, works (also from another
unit).

Repro (fpc prints `gt`):

    program t;
    {$mode objfpc}
    type
      TCmp = function(a, b: Pointer): Integer;
      TC2 = TCmp;
    function Cmp(a, b: Pointer): Integer;
    begin Result := PtrInt(a) - PtrInt(b); end;
    procedure Sort(Compare: TC2);
    begin
      if (1 > 0) and (Compare(Pointer(5), Pointer(3)) > 0) then WriteLn('gt');
    end;
    begin Sort(@Cmp); end.

Found by seven (testing/outbox/pxx-URGENT-contnrs, 2026-12-24): since
8d584f85f3 lib/rtl/contnrs.pas declared `TListSortCompare =
classes.TListSortCompare`, and no program using contnrs compiled.
b2c9679054 writes the type out again in contnrs; the gap is still open.
When it is fixed, contnrs can alias the classes type again.

## Fixed 2026-12-24

The alias copies the signature (pasparser_decl.inc, the general alias arm).
contnrs keeps its written-out type until the pin has this.
Test: test/test_another_name_for_a_procedural_type.pas (= fpc).
