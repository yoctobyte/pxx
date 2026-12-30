program test_short_string_elements_in_a_record;
{ where the length and the characters of a string[N] element land, byte by byte }
{$mode objfpc}{$H+}
type S7 = string[7]; TA = packed record f0: Byte; f2: array[1..3] of S7; f3: Byte; end; TC = record f2: array[1..3] of S7; f3: Byte; end; TX = record f2: array[1..3] of ShortString; end; T1 = record s: S7; e: Byte; end;
var a: TA; c: TC; x: TX; z: array[0..2] of S7; w: T1; y: array[0..1] of T1; i: Integer; l: string; pc: ^TC;
procedure D(const n: string; p: PByte; c: Integer); var i: Integer; begin Write(n, ': '); for i := 0 to c - 1 do Write(p[i], ' '); WriteLn; end;
begin
  l := 'hey'; i := 2;
  a.f2[2] := 'two'; D('packed const', @a, 26); a.f2[i] := l; D('packed var', @a, 26); a.f2[1] := a.f2[2]; D('packed copy', @a, 26);
  c.f2[2] := 'two'; D('plain const', @c, 25); c.f2[i] := l; D('plain var', @c, 25); pc := @c; pc^.f2[1] := 'pq'; D('ptr', @c, 25);
  x.f2[2] := 'two'; D('ss', @x.f2[2], 12); z[1] := 'two'; D('arr', @z, 24); w.s := 'two'; D('fld', @w, 9); y[1].s := 'two'; D('arrrec', @y, 18);
  a.f2[3] := 'x' + l; D('concat', @a, 26); a.f2[3][1] := 'Z'; D('char', @a, 26); SetLength(a.f2[3], 2); WriteLn(Length(a.f2[3]), a.f2[3]);
end.
