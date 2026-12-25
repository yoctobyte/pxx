{ mode delphi: copies between variables, fields, elements and parameters. }
{$mode delphi}
type TG = function: Integer of object; TF = function: Integer; TFS = function: string; TI = class N: Integer; function V: Integer; end; TH = class FG, FG2: TG; FF, FF2: TF; property PG: TG read FG write FG2; end;
 TR = record G: TG; F: TF; end;
function TI.V: Integer; begin Inc(N); Result := N; end; function Se: Integer; begin Result := 7; end; function Sx: string; begin Result := 'sx'; end;
procedure TakeG(x: TG); begin WriteLn('g', x()); end; procedure TakeF(x: TF); begin WriteLn('f', x()); end;
var i: TI; g, g2: TG; f, f2: TF; h: TH; r, r2: TR; a: array[0..1] of TF; b: array of TG; s: TFS; st: string; n: Integer;
begin i := TI.Create; g := i.V; f := Se; h := TH.Create; g2 := g; f2 := f; h.FG := g; h.FF := f; h.FG2 := h.FG; h.FF2 := h.FF; r.G := h.FG; r.F := h.FF2; r2 := r; a[0] := f; a[1] := a[0]; a[0] := r.F; SetLength(b, 2); b[0] := r.G; b[1] := b[0]; g := h.FG2; f := a[1]; h.PG := b[1];
 TakeG(g); TakeG(h.FG2); TakeG(b[1]); TakeG(r2.G); TakeF(f); TakeF(a[0]); TakeF(r2.F); TakeF(h.FF2); s := Sx; st := s; WriteLn(st, Assigned(g), Assigned(h.FG), @f <> nil, @f = @f2); n := b[1]; WriteLn(n); n := r2.G + a[1]; WriteLn(n);
 if h.FF2 > 3 then WriteLn('ok'); g := nil; h.FG := nil; a[1] := nil; WriteLn(Assigned(g), Assigned(h.FG), Assigned(a[1]));
end.
