program test_an_index_on_a_result_that_is_an_array_of_variants; {$mode objfpc}{$H+}
uses variants;
type V1 = array[1..1] of Variant; V2 = array[1..2] of Variant; V3 = array[0..1, 0..1] of Variant; TC = class function v: V2; virtual; end; TF = function: V2;
type DV = array of Variant; var q: string; function fd: DV; begin setlength(result, 2); result[1] := q + #103; end; function va: Variant; begin va := vararrayof([1, 7]); end;
function f1: V1; begin result[1] := q + 'a'; end;
function f2: V2; begin result[1] := q + 'b'; result[2] := q + 'c'; end;
function f3: V3; begin result[1, 0] := q + 'd'; result[0, 0] := q + 'e'; end;
function TC.v: V2; begin result := f2; end;
procedure c0; var a: V1; i: Integer; begin for i := 1 to 3 do a := f1; write(string(a[1])); end;
procedure c1; var a, b: V2; i: Integer; begin for i := 1 to 3 do begin a := f2; if i = 2 then b := a; end; write(string(a[1]), string(b[1]), string(b[2])); end;
procedure c2; var a: V3; i: Integer; begin for i := 1 to 3 do a := f3; write(string(a[1][0]), string(a[0][0])); end;
procedure c3; var i: Integer; begin for i := 1 to 3 do write(string(f2[2]), string(fd[1]), string(f3[1, 0]), string(va[1])); f2; f1; end;
procedure c4; var c: TC; d: array of V2; i: Integer; begin c := TC.Create; setlength(d, 3); for i := 0 to 2 do d[i] := c.v; write(string(d[0][1]), string(d[2][2])); c.free; end;
procedure c5; var p: TF; d: array of V2; i: Integer; begin p := @f2; setlength(d, 3); for i := 0 to 2 do d[i] := p(); write(string(d[0][1]), string(d[1][1]), string(d[2][2])); end;
var h: PtrUInt; i, k: Integer;
begin q := 'q'; q := q + 'r'; for k := 0 to 5 do begin for i := 1 to 5 do begin if i = 4 then h := getheapstatus.totalallocated; case k of 0: c0; 1: c1; 2: c2; 3: c3; 4: c4; 5: c5; end; end; writeln(getheapstatus.totalallocated - h); end; end.
