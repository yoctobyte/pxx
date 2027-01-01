program test_array_results_to_open_arrays_of_rows; {$mode objfpc}{$H+}
var kase: Integer;
type TD = array of Word; A1 = array[1..2] of TD; VS = array[0..1] of string; VW = array[0..2] of Word; AS_ = array[3..4] of string; AD2 = array[0..1] of array of string; M = array[0..1] of VW; AR = array[0..1] of A1;
function f1: A1; var i: Integer; begin for i := 1 to 2 do begin setlength(result[i], i); result[i][i - 1] := i * 5; end; end; function fs: VS; begin result[0] := 'p'; result[1] := 'q' + chr(65); end; function fw: VW; begin result[0] := 1; result[1] := 2; result[2] := 3; end; function f2: AD2; begin setlength(result[1], 1); result[1][0] := 'zz'; end; function fm: M; begin result[0] := fw; result[1] := fw; result[1][2] := 8; end; function fr: AR; begin result[0] := f1; result[1] := f1; end;
procedure d1(const x: array of TD); begin write(length(x), length(x[1]), x[1][1], ' '); end; procedure d1v(x: array of TD); begin write(length(x), length(x[1]), x[1][1], ' '); setlength(x[1], 5); end; procedure rs(const x: array of VS); begin write(length(x), x[0][1], ' '); end; procedure rw(const x: array of VW); begin write(length(x), x[high(x)][2], ' '); end; procedure rwv(x: array of VW); begin write(length(x), x[high(x)][2], ' '); end; procedure s1(const x: array of string); begin write(length(x), x[1], ' '); end; procedure ra(x: array of A1); begin write(length(x), x[high(x)][2][1], ' '); end;
var a: A1; h0: PtrUInt; i: Integer; s: VS; w: VW;
procedure c0; begin d1(f1); end; procedure c1; begin d1v(f1); d1v(a); write(length(a[2])); end; procedure c2; begin rs(fs); s := fs; rs(s); end; procedure c3; begin rw(fw); w := fw; rw(w); rwv(fw); end; procedure c4; begin rw(fm); rwv(fm); end; procedure c5; begin s1(fs); end; procedure c6; begin ra(fr); ra(f1); ra(a); end;
procedure main;
begin case kase of 0: c0; 1: c1; 2: c2; 3: c3; 4: c4; 5: c5; 6: c6; 7: begin c0; c1; c2; c5; c6; h0 := getheapstatus.totalallocated; for i := 1 to 10 do begin c0; c1; c2; c3; c4; c5; c6; end; write(getheapstatus.totalallocated - h0); end; end; writeln;
end;
begin a := f1;
  for kase := 0 to 7 do main;
end.
