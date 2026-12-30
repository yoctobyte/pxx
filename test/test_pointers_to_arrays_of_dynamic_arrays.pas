program test_pointers_to_arrays_of_dynamic_arrays;
{$mode objfpc}{$H+}
type S7 = string[7]; TSt = set of Byte; TR = record f0: string; k: Integer; end; TI = array of LongInt; TT = array[0..1] of TI; TS = array of S7; TTS = array[1..2] of TS; TE = array of TSt; TTE = array[0..1] of TE; TRd = array of TR; TTR = array[0..1] of TRd; TA = array of string; TTA = array[0..1] of TA; TTT = array[0..1] of array of TI;
var p: ^TT; s: ^TTS; e: ^TTE; r: ^TTR; a: ^TTA; c: array[0..1] of ^TT; t: ^TTT; i: Integer; v: TI; w: TA; l: string;
procedure O(const x: array of LongInt); var i: Integer; begin for i := 0 to High(x) do Write(x[i], ' '); WriteLn; end;
begin
  i := 1; New(p); New(s); New(e); New(r); New(a); New(t); New(c[1]); l := 'abcdefghijkl';
  SetLength(p^[1], 3); p^[1][2] := 5; p^[i][i] := 4; O(p^[1]); v := p^[1]; v[0] := 9; O(p^[i]); p^[0] := v; O(p^[0]); p^[0] := Copy(p^[1]); p^[0][0] := 8; O(p^[1]); O(p^[0]); WriteLn(Length(p^[1]), High(p^[i])); p^[1] := nil; WriteLn(Length(p^[1]), Length(v));
  SetLength(s^[2], 2); s^[2][1] := 'q'; s^[2][0] := l; WriteLn(s^[2][0], s^[2][1], s^[2][0][2]); SetLength(e^[1], 2); e^[1][1] := [1, 2]; e^[1][i - 1] := e^[1][1] * [2, 3] + [7]; WriteLn(1 in e^[1][0], 2 in e^[1][0], 7 in e^[1][0]);
  SetLength(r^[1], 2); r^[1][0].f0 := 'x' + l; r^[1][1].k := 3; r^[1][1].f0 := r^[1][0].f0 + 'y'; r^[0] := r^[1]; WriteLn(r^[0][1].f0, r^[i][i].k); SetLength(r^[1], 1); WriteLn(Length(r^[0]), Length(r^[1]));
  SetLength(a^[1], 2); a^[1][1] := l + 'z'; w := a^[1]; a^[1] := nil; WriteLn(w[1]); a^[0] := w; w := nil; WriteLn(a^[0][1], a^[0][1][3]); SetLength(c[1]^[1], 2); c[1]^[1][1] := 6; O(c[1]^[1]); SetLength(t^[1], 2, 2); t^[1][1][1] := 77; WriteLn(t^[1][1][1], Length(t^[1]), Length(t^[1][0])); for i in p^[0] do Write(i, ';'); WriteLn;
  Insert(5, p^[0], 1); O(p^[0]); Delete(p^[0], 0, 2); O(p^[0]); Dispose(p); Dispose(s); Dispose(e); Dispose(r); Dispose(a); Dispose(t);
end.
