{ see below }
{ one value or one row for an open array: a cast object, a set, a row of a matrix, a slice }
program ad4;
{$mode objfpc}{$H+}
type TI = array of Integer; TM = array[0..1, 0..2] of Integer; TS = set of 0..15; TC = class V: Integer; end; TD = class(TC) end;
procedure Q(const a: array of Integer); var i: Integer; begin Write(Length(a), ':'); for i in a do Write(' ', i); WriteLn; end;
procedure V(var a: array of Integer); begin a[High(a)] := 99; end;
procedure R(const a: array of TM); begin WriteLn(Length(a), a[0][1, 2]); end;
procedure S(const a: array of TS); begin WriteLn(Length(a), 3 in a[0]); end;
procedure C(const a: array of TC); begin WriteLn(Length(a), a[High(a)].V); end;
procedure N(a: array of Integer; b: Integer); begin a[0] := b; Q(a); end;
procedure I6(const a: array of Int64); begin WriteLn(Length(a), ' ', a[High(a)]); end;
var d2: array of TI; m: TM; s1: TS; o: TD; x: TI; f: array[5..7] of Integer = (1, 2, 3); y: Int64;
begin
  SetLength(d2, 2); d2[1] := TI.Create(4, 5, 6); Q(d2[1]); V(d2[1]); Q(d2[1]); m[1, 2] := 8; Q(m[1]); V(m[0]); WriteLn(m[0, 2]); R([m]); s1 := [3]; S([s1, []]); o := TD.Create; o.V := 4; C([o, TC(o)]); C(TC(o)); N(f, 9); Q(f); x := nil; Q(x); Q([]); y := 7; I6([y, Int64(1) shl 40]); I6(y); Q(Copy(d2[1], 1, 2)); Q(f[6..7]);
end.
