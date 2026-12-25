{ An implicit operator from a record to a number or string, on every kind of call; index properties on Self. }
{$mode objfpc}{$H+}
uses SysUtils;
type TW = record v, a, b: Integer; end;
 TC = class private FI: Integer; FW: TW; function GI(n: Integer): Integer; procedure SI(n, aV: Integer); function GW: TW; function GWi(n: Integer): TW; function GO: TC;
 public property A: Integer index 1 read GI write SI; property B: Integer index 2 read GI write SI; property W: TW read GW; property Wi: TW index 7 read GWi; property O: TC read GO;
  procedure P(q: Integer; t2: string); function F(q: Integer): Integer; class procedure CP(q: Integer); class function CF(q: Integer): Integer; procedure T; end;
operator := (const w: TW) r: Integer; begin r := w.v; end;
operator := (const w: TW) r: string; begin r := 'w' + IntToStr(w.v); end;
function TC.GI(n: Integer): Integer; begin Result := FI * 10 + n; end;
procedure TC.SI(n, aV: Integer); begin FI := aV * n; end;
function TC.GW: TW; begin Result := FW; end;
function TC.GWi(n: Integer): TW; begin Result := FW; Result.b := n; end;
function TC.GO: TC; begin Result := Self; end;
procedure TC.P(q: Integer; t2: string); begin WriteLn(q, t2); end;
function TC.F(q: Integer): Integer; begin Result := q + 1; end;
class procedure TC.CP(q: Integer); begin WriteLn('cp', q); end;
class function TC.CF(q: Integer): Integer; begin Result := q + 2; end;
var w: TW; c: TC; f: function(q: Integer): Integer;
function G(q: Integer): Integer; begin G := q; end;
procedure TC.T; begin FW.v := 3; FW.a := 4; A := 5; WriteLn(FI); B := 5; WriteLn(FI, ' ', A, ' ', B); WriteLn(W.a, Wi.b, Wi.v); P(FW, FW); WriteLn(F(FW)); CP(FW); WriteLn(CF(FW)); O.P(FW, FW); WriteLn(O.F(FW), O.O.W.a, O.A); P(W, Wi); end;
begin w.v := 42; c := TC.Create; c.T; c.O.P(w, w); WriteLn(c.O.F(w)); TC.CP(w); WriteLn(TC.CF(w)); f := @G; WriteLn(f(w)); (c as TC).P(w, w); WriteLn(c.B, c.Wi.b); end.
