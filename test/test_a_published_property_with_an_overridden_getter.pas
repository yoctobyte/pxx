{ GetOrdProp calls the override, for a bare redeclared property too. }
{$mode objfpc}{$H+}{$M+}
uses TypInfo;
type TV = class private function GA: Integer; virtual; published property A: Integer read GA; end; TW = class(TV) private function GA: Integer; override; end;
 TX = class(TW) private FQ: Integer; published property A; property Q: Integer read FQ write FQ; end;
function TV.GA: Integer; begin Result := 1; end; function TW.GA: Integer; begin Result := 2; end;
var x: TX; v: TV; begin x := TX.Create; v := TV.Create; SetOrdProp(x, 'Q', 5); WriteLn(GetOrdProp(x, 'A'), GetOrdProp(v, 'A'), x.Q, GetOrdProp(x, 'Q')); x.Free; v.Free; end.
