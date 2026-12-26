{ P(obj.F), overrides, results that are objects, overloads on the value. }
{$mode delphi}
type TF = function: string; TM = function: Integer of object; TO1 = class V: Integer; function G: Integer; virtual; function Mk: TO1; constructor Create(x: Integer); end; TFO = function: TO1; TC = class procedure P(f: TM); procedure O(f: TFO); procedure Ov(f: TF); overload; procedure Ov(i: Integer); overload; procedure Pt(p: Pointer); end;
 TO2 = class(TO1) function G: Integer; override; end;
constructor TO1.Create(x: Integer); begin V := x; end; function TO1.G: Integer; begin Result := V; end; function TO2.G: Integer; begin Result := V * 2; end; function TO1.Mk: TO1; begin Result := Self; end;
procedure TC.P(f: TM); begin WriteLn('P', f()); end; procedure TC.O(f: TFO); begin WriteLn('O', f().V); end; procedure TC.Ov(f: TF); begin WriteLn('Ovf', f()); end; procedure TC.Ov(i: Integer); begin WriteLn('Ovi', i); end; procedure TC.Pt(p: Pointer); begin WriteLn('Pt', p <> nil); end;
procedure FP(f: TM); begin WriteLn('FP', f()); end; procedure FO(f: TFO); begin WriteLn('FO', f().V); end;
var g: TO1; function S: string; begin Result := 's!'; end; function MkO: TO1; begin Result := g; end; function N: Integer; begin Result := 3; end;
var c: TC;
begin g := TO2.Create(21); c := TC.Create;
{1}FP(g.G);
{2}FO(MkO);
{3}c.P(g.G);
{4}c.O(MkO);
{5}c.Ov(S);
{6}c.Ov(N);
{7}c.Ov(g.G);
{8}FP(TO1(g).G);
end.
