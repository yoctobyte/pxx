program test_array_results_stored_through_a_parameter; {$mode objfpc}{$H+}
type D = array of Variant; F1 = array[1..1] of D; E = array of F1; DS = array of string; FS = array[1..1] of DS; ES = array of FS; V2 = array[1..2] of Variant; EV = array of V2; S2 = array[1..2] of string; E2 = array of S2; I2 = array[1..2] of array of Integer; EI = array of I2;
 R1 = record s: string; i: Integer; end; AR = array[1..2] of R1; EA = array of AR;
var q: string; g: E;
function mk: F1; begin setlength(result[1], 2); result[1][1] := q + 'a'; end;
function ms: FS; begin setlength(result[1], 2); result[1][1] := q + 'a'; end;
function mv: V2; begin result[2] := q + 'a'; end;
function m2: S2; begin result[2] := q + 'a'; end;
function mi: I2; begin setlength(result[2], 2); result[2][1] := 5; end;
function mr: AR; begin result[2].s := q + 'a'; end;
procedure fk(out x: E); begin setlength(x, 2); x[0] := mk; x[1] := mk; x[0] := mk; end;
procedure fs1(out x: ES); begin setlength(x, 2); x[0] := ms; x[1] := ms; x[0] := ms; end;
procedure fv(out x: EV); begin setlength(x, 2); x[0] := mv; x[1] := mv; x[0] := mv; end;
procedure f2(var x: E2); begin setlength(x, 2); x[0] := m2; x[1] := m2; x[0] := m2; end;
procedure fi(var x: EI); begin setlength(x, 2); x[0] := mi; x[1] := mi; x[0] := mi; end;
procedure fr(var x: EA); begin setlength(x, 2); x[0] := mr; x[1] := mr; x[0] := mr; end;
procedure c0; var a: E; begin fk(a); write(string(a[0][1][1])); end;
procedure c1; var a: ES; begin fs1(a); write(a[0][1][1]); end;
procedure c2; var a: EV; begin fv(a); write(string(a[0][2])); end;
procedure c3; var a: E2; begin f2(a); write(a[0][2]); end;
procedure c4; var a: EI; begin fi(a); write(a[0][2][1]); end;
procedure c5; var a: EA; begin fr(a); write(a[0][2].s); end;
procedure c6; var a: E; procedure n; begin a[0] := mk; end; begin setlength(a, 1); n; n; write(string(a[0][1][1])); end;
procedure c7; var a: EA; procedure n; begin a[0] := mr; end; begin setlength(a, 1); n; n; write(a[0][2].s); end;
var h: PtrUInt; i, k: Integer;
begin q := 'q'; q := q + 'r'; for k := 0 to 7 do begin for i := 1 to 5 do begin if i = 4 then h := getheapstatus.totalallocated; case k of 0: c0; 1: c1; 2: c2; 3: c3; 4: c4; 5: c5; 6: c6; 7: c7; end; end; writeln(getheapstatus.totalallocated - h); end; end.
