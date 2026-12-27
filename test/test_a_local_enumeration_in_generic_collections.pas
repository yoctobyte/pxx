{ lists and dictionaries of it }
{$mode delphi}{$H+}
uses Generics.Collections;
const a = 100; r1 = 'unit';
procedure P;
type R = (r1, r2, r3); S = set of R;
const m: array[R] of Integer = (5, 6, 7); d = r2;
var l: TList<R>; x: R; st: S; k: array[r1..r2] of Byte;
begin
  l := TList<R>.Create; l.Add(r3); l.Add(r1); st := [r1, r3];
  for x in l do begin Write(x, m[x], x in st, ' '); case x of r1: Write('one'); r2..r3: Write('more'); end; end;
  for x := Low(R) to High(R) do Write(Ord(x)); k[r2] := 3; WriteLn(k[d], SizeOf(k), Succ(r1) = r2, l[0] = r3); l.Free;
end;
procedure Q;
type R = (z1, r1, z2);
var l: TDictionary<Integer, R>; p: TPair<Integer, R>;
begin l := TDictionary<Integer, R>.Create; l.Add(4, r1); l.Add(6, z2); for p in l do Write(p.Key, Ord(p.Value), ' '); WriteLn(l.ContainsValue(z1)); l.Free; end;
begin P; Q; WriteLn(r1, a); end.
