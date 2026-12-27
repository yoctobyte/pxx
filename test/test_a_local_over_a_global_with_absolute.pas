{ bytes, strings, arrays }
{$mode objfpc}{$H+}
var g: LongInt = $01020304; s: string = 'hello'; r: record a: Integer; d: Double; end; t: array[0..3] of Integer;
procedure P;
var b: array[0..3] of Byte absolute g; w: Word absolute g; q: string absolute s; d: Double absolute r.d; x: array[0..1] of Int64 absolute t;
  procedure N; begin b[1] := 7; q := q + '!'; end;
begin WriteLn(b[0], b[3], ' ', w); b[0] := 9; N; WriteLn(q, Length(q)); d := 2.5; x[1] := 5; end;
begin P; P; s := s + 'z'; WriteLn(g, ' ', s, ' ', r.d:0:1, ' ', t[2]); end.
