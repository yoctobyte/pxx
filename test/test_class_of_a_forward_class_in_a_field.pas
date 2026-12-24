{$mode objfpc}{$H+}
type TF = class; TX = class k: class of TF; function Mk: TF; end; TF = class n: LongInt; constructor Create; virtual; end; TG = class(TF) end;
constructor TF.Create; begin n := 7; end; function TX.Mk: TF; begin Result := k.Create; end;
procedure Q(const a: array of TClass); begin WriteLn(a[0].ClassName, High(a)); end;
var x: TX; k2: class of TF = TG;
begin x := TX.Create; x.k := TG; WriteLn(x.Mk.ClassName, x.Mk.n, k2.ClassName); Q([TF, TG]); if x.k.InheritsFrom(TF) then WriteLn('ok'); end.
