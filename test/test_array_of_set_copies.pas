program test_array_of_set_copies;
type TSt = set of Byte; TA = array[0..2] of TSt; TB = array[5..6] of TSt; TM = array[0..1, 0..1] of TSt; TW = set of 0..40; TC = array[0..2] of TW; TR = record a: TA; e: Byte; end; TN = array[0..1] of TA;
procedure Put(var d: TA; const s: TA); begin d := s; end;
function F: TA; begin F[0] := [1]; F[2] := [3]; end;
var a, b: TA; c, d: TB; m, n: TM; w, v: TC; r, q: TR; x, y: TN; p: ^TA;
procedure loc; var a, b: TA; begin a[2] := [9]; b := a; WriteLn('loc ', 9 in b[2]); end;
begin
  a[0] := [1]; a[1] := [2]; a[2] := [3]; b := a; WriteLn('glob ', 1 in b[0], 2 in b[1], 3 in b[2]);
  c[5] := [1]; c[6] := [2]; d := c; WriteLn('lo5 ', 1 in d[5], 2 in d[6]);
  m[1, 1] := [4]; m[0, 1] := [5]; n := m; WriteLn('2d ', 4 in n[1, 1], 5 in n[0, 1]);
  w[2] := [33]; v := w; WriteLn('wide ', 33 in v[2]);
  r.a := a; WriteLn('field ', 3 in r.a[2]); q := r; WriteLn('rec ', 3 in q.a[2]); q.a := r.a; WriteLn('ff ', 3 in q.a[2]); FillChar(b, SizeOf(b), 0); b := r.a; WriteLn('back ', 3 in b[2]);
  FillChar(b, SizeOf(b), 0); Put(b, a); WriteLn('put ', 3 in b[2]); FillChar(b, SizeOf(b), 0); b := F; WriteLn('fun ', 3 in b[2]);
  x[1] := a; WriteLn('elem ', 3 in x[1][2]); y := x; WriteLn('nest ', 3 in y[1][2]); New(p); p^ := a; WriteLn('ptr ', 3 in p^[2]); FillChar(b, SizeOf(b), 0); b := p^; WriteLn('ptrback ', 3 in b[2]); FillChar(b, SizeOf(b), 0); b := x[1]; WriteLn('elback ', 3 in b[2]); loc;
end.
