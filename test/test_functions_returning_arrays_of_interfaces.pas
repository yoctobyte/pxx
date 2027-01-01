program test_functions_returning_arrays_of_interfaces; {$mode objfpc}{$H+}
uses variants;
type IFoo = interface function N: Integer; end; TI3 = array[1..3] of IFoo; TV3 = array[1..3] of Variant; TS3 = array[1..3] of string; TD3 = array[1..3] of array of string; R = packed record a: Byte; i: TI3; v: TV3; s: TS3; end; TT = array[0..1] of TI3; TR2 = array[1..2] of R;
var q: string; gi: TI3;
procedure w(const s: string); begin writeln(s); flush(output); end;
procedure dirt; var a: array[0..900] of Byte; i: Integer; begin for i := 0 to 900 do a[i] := 77; if a[random(900)] = 3 then halt; end;
function f1: TI3; begin end;
function f2: TV3; begin result[1] := q; end;
function f3: TS3; begin result[1] := q; end;
function f4: TD3; begin setlength(result[2], 2); end;
function f5: R; begin result.s[1] := q; end;
function f6: TT; begin result[1][1] := nil; end;
function f7: TR2; begin result[1].s[1] := q; end;
procedure a0; var d: TI3; begin d[1] := nil; w('a0'); end;
procedure a1; var d: TI3; begin d := gi; w('a1'); end;
procedure a2; begin f1; w('a2'); end;
procedure a3; var d: TI3; begin d := f1; w('a3'); end;
procedure a4; var d: TV3; begin d := f2; w(d[1]); end;
procedure a5; var d: TS3; begin d := f3; w(d[1]); end;
procedure a6; var d: TD3; begin d := f4; w('a6'); end;
procedure a7; var d: R; begin d := f5; w(d.s[1]); end;
procedure a8; var d: TT; begin d := f6; w('a8'); end;
procedure a9; var d: TR2; begin d := f7; w(d[1].s[1]); end;
procedure b0; var d: TT; begin d[0] := gi; gi := d[1]; w('b0'); end;
procedure b1; var d: TT; begin d[1] := f1; w('b1'); end;
begin q := 'q'; q := q + 'q'; dirt; a0; writeln; a1; writeln; a2; writeln; a3; writeln; a4; writeln; a5; writeln; a6; writeln; a7; writeln; a8; writeln; a9; writeln; b0; writeln; b1; writeln; end.
