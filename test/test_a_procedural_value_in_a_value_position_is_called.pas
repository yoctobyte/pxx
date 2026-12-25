{ mode delphi: a function or method pointer as operand, Write argument or argument. }
{$mode delphi}
type TG = function: Integer of object; TF = function: Integer; TS = function: string; TI = class N: Integer; function V: Integer; end;
  TH = class FG: TG; procedure Num(n: Integer); end;
function TI.V: Integer; begin Inc(N); Result := N; end; procedure TH.Num(n: Integer); begin WriteLn('num ', n); end;
function Se: Integer; begin Result := 7; end; function Sx: string; begin Result := 'sx'; end; procedure FN(n: Integer); begin WriteLn('fn ', n); end; procedure FS(const s: string); begin WriteLn(s); end;
var i: TI; g: TG; f: TF; s: TS; n: Integer; h: TH; st: string; a: array[0..1] of TF;
begin
  i := TI.Create; h := TH.Create; g := i.V; f := Se; s := Sx; h.FG := i.V; a[1] := Se; WriteLn(g); WriteLn(f); WriteLn(s); WriteLn(h.FG); WriteLn(a[1]);
  n := g; WriteLn(n); n := f; WriteLn(n); st := s; WriteLn(st); n := h.FG; WriteLn(n); FN(f); FN(g); h.Num(f); h.Num(g); FS(s); n := f + 1; WriteLn(n); n := g + g; WriteLn(n); if f = 7 then WriteLn('eq'); if g > 3 then WriteLn('gt'); WriteLn(s + '!'); n := h.FG + 1; WriteLn(n); FN(h.FG); FN(f * 2); end.
