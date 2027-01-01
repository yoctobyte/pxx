program test_copies_of_records_with_variant_arrays; {$mode objfpc}{$H+}
uses variants;
type TF = array[1..2] of Variant; R = record v: TF; end; R2 = record s: string; v: array[0..1, 0..1] of Variant; end; 
var q: string; 
procedure w(const s: string); begin write(s, '.'); end;
procedure c0; var d, e: R; begin d.v[1] := q + 'a'; d.v[2] := q + 'b'; e := d; e.v[1] := 5; e.v[2] := 6; w(q + 'z'); w(d.v[1]); w(q+'y'); w(d.v[2]); end;
procedure c1; var d, e: array of R; begin setlength(d, 2); d[1].v[1] := q + 'a'; d[1].v[2] := q + 'b'; e := copy(d); e[1].v[1] := 5; e[1].v[2] := 6; w(q + 'z'); w(d[1].v[1]); w(q+'y'); w(d[1].v[2]); end;
procedure c2; var d, e: array of R2; begin setlength(d, 2); d[1].v[1][0] := q + 'a'; d[1].v[0][1] := q + 'b'; e := copy(d); e[1].v[1][0] := 5; e[1].v[0][1] := 6; w(q + 'z'); w(d[1].v[1][0]); w(q+'y'); w(d[1].v[0][1]); end;
procedure c3; var d, e: array[0..1] of R; begin d[1].v[1] := q + 'a'; d[1].v[2] := q + 'b'; e := d; e[1].v[1] := 5; e[1].v[2] := 6; w(q + 'z'); w(d[1].v[1]); w(q+'y'); w(d[1].v[2]); end;
procedure p(x: R); begin x.v[1] := 5; x.v[2] := 6; w(q + 'z'); w(q + 'y'); end;
procedure c4; var d: R; begin d.v[1] := q + 'a'; d.v[2] := q + 'b'; p(d); w(d.v[1]); w(d.v[2]); end;
function f(const x: R2): R2; begin f := x; end;
procedure c5; var d, e: R2; begin d.v[1][1] := q + 'a'; d.v[0][0] := q + 'b'; e := f(d); e.v[1][1] := 5; e.v[0][0] := 6; w(q + 'z'); w(q + 'y'); w(d.v[1][1]); w(d.v[0][0]); end;
procedure all; begin c0; c1; c2; c3; c4; c5; end;
var h: PtrUInt; k: Integer;
begin q := 'q'; q := q + 'q'; c0; writeln; c1; writeln; c2; writeln; c3; writeln; c4; writeln; c5; writeln; begin all; h := getheapstatus.totalallocated; for k := 1 to 9 do all; writeln(getheapstatus.totalallocated - h); end; writeln; writeln; end.
