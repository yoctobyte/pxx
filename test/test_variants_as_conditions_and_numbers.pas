{ if v, while v, until v; v as a for bound, case selector, index, length and argument of Trunc. }
{$mode objfpc}{$H+}
uses Variants;
type TR = record v: Variant; end;
function F(b: Boolean): Variant; begin F := b; end;
function P(const q: Variant): Integer; begin if q then P := 1 else P := 0; end;
procedure Conditions;
var x: Variant; n: Integer; r: TR; a: array of Variant; b: Boolean;
begin
  x := False; if x then WriteLn('BAD') else WriteLn('ok'); if not x then WriteLn('ok') else WriteLn('BAD');
  n := 0; while x do begin Inc(n); if n > 2 then Break; end; WriteLn(n); repeat Inc(n); x := n > 3; until x; WriteLn(n);
  if F(False) then WriteLn('BAD') else WriteLn('ok'); if F(True) then WriteLn('ok');
  r.v := False; if r.v then WriteLn('BAD') else WriteLn('ok'); SetLength(a, 1); a[0] := False; if a[0] then WriteLn('BAD') else WriteLn('ok');
  if x and r.v then WriteLn('BAD') else WriteLn('ok'); r.v := 0; if r.v then WriteLn('BAD') else WriteLn('ok'); r.v := 'True'; if r.v then WriteLn('ok');
  WriteLn(P(False), P(True), P(0), P(2)); b := True; r.v := False; if b and r.v then WriteLn('BAD'); if b or r.v then WriteLn('ok');
  if r.v or (n = 0) then WriteLn('BAD'); if (n > 0) and not r.v then WriteLn('ok');
end;
procedure Numbers;
var v: Variant; i: Integer; s: string; o: array of Variant;
begin
  v := 2; for i := 1 to v do Write(i); for i := v downto 1 do Write(i); for i := v to v * 2 do Write(i); WriteLn;
  s := 'abcd'; Write(s[v]); s[v] := 'Z'; WriteLn(s, s[v + 1]); v := 3; SetLength(o, v); o[v - 1] := v; WriteLn(Length(o), o[2]);
  case v of 1: WriteLn('one'); 3: WriteLn('three'); else WriteLn('else'); end; case v + 2 of 1..4: WriteLn('low'); 5: WriteLn('five'); end;
  v := 1.5; WriteLn(Trunc(v), Round(v), Int(v):0:1, Frac(v):0:1); v := -4; WriteLn(Abs(v):0:1, Sqr(v):0:1); v := 70; WriteLn(Chr(v));
end;
begin Conditions; Numbers; Halt(Variant(0)); end.
