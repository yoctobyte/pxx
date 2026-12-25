{ A property, method or class variable of the class hides a global in its methods. }
{$mode objfpc}{$H+}
type TR = record v: Integer; end;
 TB = class FQ: Integer; function GP: Integer; function GR: TR; procedure SP(aV: Integer); class var CV: Integer; property P: Integer read GP write SP; property Q: Integer read FQ write FQ; property R: TR read GR; class property CP: Integer read CV; function M: Integer; end;
 TC = class(TB) procedure T; end;
var p, q, m, fq, cv, cc, cp: Integer; r: TR; self2: Integer;
function TB.GP: Integer; begin Result := FQ + 100; end;
function TB.GR: TR; begin Result.v := 55; end;
procedure TB.SP(aV: Integer); begin FQ := aV; end;
function TB.M: Integer; begin Result := 66; end;
procedure TC.T; begin WriteLn(p, ' ', q, ' ', fq, ' ', m, ' ', cv, ' ', cc, ' ', cp, ' ', r.v); p := 8; WriteLn(p, ' ', p + 1); q := 9; WriteLn(fq); end;
var c: TC;
begin p := 1; q := 2; m := 3; fq := 4; cv := 5; cc := 6; cp := 7; r.v := 8; c := TC.Create; c.FQ := 20; TB.CV := 30; c.T; WriteLn(p, q, m, fq); end.
