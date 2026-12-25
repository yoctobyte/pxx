{ Length(F), High(c.Fix), Low. }
{$mode delphi}
uses SysUtils;
type TF3 = array[5..7] of Integer; TR = record X: Integer; function Fix: TF3; function Sh: string; end; TC = class function Fix: TF3; function Sh: string; end; function F: TF3; begin Result[6] := 2; end; function S: string; begin Result := 'wide'; end; function TR.Fix: TF3; begin Result[7] := X; end; function TR.Sh: string; begin Result := 'wide'; end; function TC.Fix: TF3; begin Result[6] := 4; end; function TC.Sh: string; begin Result := 'wide'; end; var r: TR; c: TC; i: Integer; begin c := TC.Create; WriteLn(Length(F), High(F), Low(F)); i := 0; WriteLn(i); WriteLn(Length(c.Fix), High(c.Fix), Low(c.Fix)); end.
