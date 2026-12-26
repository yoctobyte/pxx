{ for x in m[i], in constants, fields, pointers. }
{$mode objfpc}{$H+}
type TR = record N: array[0..1, 0..2] of string; M: array[1..2, 1..3] of Integer; end; TRow = array[0..2] of string; TA = array[0..1] of TRow; TD = array of array of string; TMix = array[0..1] of array of Integer;
const C: array[0..1] of array[0..2] of string = (('a', 'bb', 'c'), ('d', '', 'ff'));
var r: TR; s: string; i, k: Integer; a: TA; d: TD; mx: TMix; ch: Char; p: ^TA;
begin
  for i := 0 to 1 do for k := 0 to 2 do begin r.N[i, k] := Chr(65 + i * 3 + k) + 'x'; r.M[i + 1, k + 1] := i * 10 + k; end; a[1] := r.N[1]; a[0] := C[0]; SetLength(d, 2, 2); d[1][0] := 'dd'; d[1][1] := 'ee'; SetLength(mx[1], 3); mx[1][2] := 8;
  for i := 0 to 1 do for s in C[i] do Write('[', s, ']');
  for s in r.N[1] do Write(s);
  for k in r.M[2] do Write(k, ' ');
  for s in a[0] do Write(s);
  for s in d[1] do Write(s);
  for k in mx[1] do Write(k);
  for ch in C[1][2] do Write(ch);
  for ch in d[1, 0] do Write(ch);
  p := @a; for s in p^[1] do Write(s);
  WriteLn;
end.
