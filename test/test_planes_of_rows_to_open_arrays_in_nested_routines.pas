program test_planes_of_rows_to_open_arrays_in_nested_routines; {$mode objfpc}
var kase: Integer;
type T1 = array[0..1] of Integer; T2 = array[2..4] of T1; T3 = array[0..0] of T2; T3b = array[0..1] of T2; V1 = array[0..1] of string; V2 = array[2..4] of V1; V3 = array[0..0] of V2;
procedure o(var x: array of T1); begin write(length(x), ':', x[high(x)][1], ' '); x[0][0] := 9; end; procedure oc(const x: array of T1); begin write(length(x), ':', x[high(x)][1], ' '); end; procedure ob(x: array of T1); begin write(length(x), ':', x[high(x)][1], ' '); end; procedure s(const x: array of V1); begin write(length(x), ':', x[high(x)][1], ' '); end;
procedure f(var a: T3); var i, j: Integer; begin for i := 2 to 4 do for j := 0 to 1 do a[0][i][j] := i * 10 + j; end; procedure fb(var a: T3b); var i, j, k: Integer; begin for k := 0 to 1 do for i := 2 to 4 do for j := 0 to 1 do a[k][i][j] := k * 100 + i * 10 + j; end; procedure fs(var a: V3); var i, j: Integer; begin for i := 2 to 4 do for j := 0 to 1 do a[0][i][j] := chr(60 + i * 10 + j); end;
procedure run(k: Integer); var a: T3; b: T3b; v: V3; p: ^T3; z: Integer;
 procedure n0; begin o(a[0]); write(a[0][2][0]); end; procedure n1; begin oc(a[0]); ob(a[0]); end; procedure n2; begin o(b[1]); oc(b[1]); ob(b[0]); end; procedure n3; begin s(v[0]); end; procedure n6; begin o(p^[0]); z := 0; oc(a[z]); oc(b[z + 1]); end;
begin f(a); fb(b); fs(v); p := @a; case k of 0: n0; 1: n1; 2: n2; 3: n3; 4: begin o(a[0]); oc(b[1]); ob(a[0]); s(v[0]); end; 5: begin z := 1; oc(b[z]); o(b[z]); z := 0; o(a[z]); end; 6: n6; end; end;
procedure main;
begin case kase of 0: run(0); 1: run(1); 2: run(2); 3: run(3); 4: run(4); 5: run(5); 6: run(6); end; writeln;
end;
begin
  for kase := 0 to 6 do main;
end.
