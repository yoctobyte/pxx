program test_short_string_array_result_as_open_array;
{$mode objfpc}{$H+}
type TSt = string[20]; TA = array[0..2] of TSt;
var oo: TA;
function Same(x: TA): TA; begin Result := x; end;
procedure OA(const x: array of TSt); begin WriteLn(High(x), Length(x[High(x)]), x[2]); oo[2] := x[High(x)]; WriteLn(oo[2]); end;
procedure t; var a: TA; i: Integer; begin a[2] := '3'; OA(a); OA(Same(a)); end;
procedure t2; var a: TA; i: Integer; begin i := 1; a[0] := '1'; a[1] := '2'; a[2] := '3'; OA(Same(a)); end;
begin t; t2; end.
