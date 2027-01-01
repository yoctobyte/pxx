program test_default_properties_and_array_results_of_objects; {$mode objfpc}{$H+}
type T = class v: Integer; function g(i: Integer): string; property it[i: Integer]: string read g; default; end; AT = array[1..2] of T; DT = array of T;
 O = class a, b: T; constructor Create; function fa: AT; function da: DT; property pa: AT read fa; end;
function T.g(i: Integer): string; begin result := chr(64 + v) + chr(48 + i); end;
constructor O.Create; begin a := T.Create; a.v := 1; b := T.Create; b.v := 2; end;
function O.fa: AT; begin result[1] := a; result[2] := b; end; function O.da: DT; begin setlength(result, 2); result[0] := a; result[1] := b; end;
var x: O; begin x := O.Create; writeln(x.fa[2].v, x.da[1].v, x.pa[1].v, x.fa[1][5], x.da[0][6], x.a[7]); end.
