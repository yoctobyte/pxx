program test_copies_of_arrays_of_variant_rows; {$mode objfpc}{$H+}
uses variants;
type TF = array[1..2] of Variant; TDV = array of TF;
var q: string; 
procedure w(const s: string); begin write(s, '.'); end;
procedure c0; var d, e: TDV; x: Variant; begin setlength(d, 2); d[1][1] := q + 'a'; e := copy(d); e[1][1] := 'n'; x := d[1][1]; w(x); w(e[1][1]); w(x); w(d[1][1]); end;
procedure c1; var d, e: TDV; x: Variant; begin setlength(d, 2); d[1][1] := q + 'a'; e := copy(d); e[1][1] := 'n'; x := d[1][1]; w(d[1][1]); w(x); w(e[1][1]); w(x); end;
procedure c2; var d, e: TDV; x: Variant; begin setlength(d, 2); d[1][1] := q + 'a'; e := copy(d); x := d[1][1]; w(d[1][1]); w(x); w(e[1][1]); w(x); end;
procedure c3; var d, e: TDV; x: Variant; begin setlength(d, 2); d[1][1] := q + 'a'; e := copy(d); e[1][1] := 5; w(d[1][1]); w(q + 'z'); w(d[1][1]); w(q+'y'); w(d[1][1]); end;
procedure c4; var d, e: array of Variant; x: Variant; begin setlength(d, 2); d[1] := q + 'a'; e := copy(d); e[1] := 5; w(d[1]); w(q + 'z'); w(d[1]); w(q+'y'); w(d[1]); end;
procedure c5; var d, e: array of record v: Variant; end; x: Variant; begin setlength(d, 2); d[1].v := q + 'a'; e := copy(d); e[1].v := 5; w(d[1].v); w(q + 'z'); w(d[1].v); w(q+'y'); w(d[1].v); end;
procedure c6; var d, e: array of array[1..2] of record v: Variant; s: string; end; x: Variant; begin setlength(d, 2); d[1][2].v := q + 'a'; d[1][2].s := q + 'b'; e := copy(d); e[1][2].v := 5; e[1][2].s := ''; w(d[1][2].v); w(q + 'z'); w(d[1][2].s); w(q+'y'); w(d[1][2].v); end;
procedure c7; var d, e: array of TF; x: Variant; begin setlength(d, 2); d[1][1] := q + 'a'; d[1][2] := q + 'b'; e := d; setlength(e, 3); e[1][1] := 5; e[1][2] := 6; w(d[1][1]); w(q + 'z'); w(d[1][2]); w(q+'y'); w(d[1][1]); end;
begin q := 'q'; q := q + 'q'; c0; writeln; c1; writeln; c2; writeln; c3; writeln; c4; writeln; c5; writeln; c6; writeln; c7; writeln; writeln; end.
