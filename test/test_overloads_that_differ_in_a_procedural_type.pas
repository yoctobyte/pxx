{ E(x: M1) and E(x: M2): two routines, picked by signature. }
{$mode objfpc}{$H+}
uses Classes;
type M1 = procedure(const s: string) of object; M2 = procedure(const s: string; const i: Integer) of object; P1 = procedure(a: Integer); P2 = function(a, b: Integer): Integer;
 TT = class procedure A(const s: string); procedure B(const s: string; const i: Integer); procedure E(x: M1); overload; procedure E(x: M2); overload; end;
procedure TT.A(const s: string); begin Write('A', s); end; procedure TT.B(const s: string; const i: Integer); begin Write('B', s, i); end;
procedure TT.E(x: M1); begin x('p'); end; procedure TT.E(x: M2); begin x('q', 3); end;
procedure F(x: M1); overload; begin x('f'); end; procedure F(x: M2); overload; begin x('g', 4); end;
procedure G(x: P1); overload; begin x(1); end; procedure G(x: P2); overload; begin WriteLn(x(1, 2)); end;
procedure Pa(a: Integer); begin WriteLn('Pa', a); end; function Pb(a, b: Integer): Integer; begin Result := a * 10 + b; end;
var t: TT; m: M1; n: M2; l: TStringList; begin t := TT.Create; m := @t.A; n := @t.B; t.E(m); t.E(n); F(m); F(n); t.E(@t.A); t.E(@t.B); F(@t.A); F(@t.B); WriteLn; G(@Pa); G(@Pb);
 l := TStringList.Create; l.Add('x'); l.Add('y'); l.ForEach(@t.A); l.ForEach(@t.B); WriteLn; end.
