program test_sized_boolean_array_parameters; {$mode objfpc}
type TW = array[0..1] of WordBool; TR = record a: TW; b: array[0..1] of LongBool; end;
var w: TW; d: array of ByteBool; r: TR; p: ^TW;
procedure p3(const q: TW); begin writeln(q[1], ' ', not q[1]); end;
procedure p4(const q: array of WordBool); begin writeln(q[1], ' ', not q[1]); end;
begin w[1] := true; setlength(d, 2); d[1] := true; r.a := w; r.b[1] := true; p := @w; writeln(w[1], ' ', not w[1]); writeln(d[1], ' ', not d[1]); writeln(r.a[1], not r.a[1], r.b[1], not r.b[1]); writeln(p^[1], not p^[1]); p3(w); p4(w); end.
