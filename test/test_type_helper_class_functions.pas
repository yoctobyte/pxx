{ class routines of type helpers by the name of the type }
{$mode objfpc}{$H+}{$modeswitch typehelpers}
type TI = type helper for Integer class function Zero: Integer; static; class function Mk(n: Integer): Integer; static; end; TS = type helper for string class function E: string; static; end;
 TD = type helper for Double class procedure Q; static; end; TE = (ea, eb); TEH = type helper for TE class function Cnt: Integer; static; end;
class function TI.Zero: Integer; begin Result := 0; end; class function TI.Mk(n: Integer): Integer; begin Result := n * 2; end; class function TS.E: string; begin Result := 'empty'; end; class procedure TD.Q; begin WriteLn('q'); end; class function TEH.Cnt: Integer; begin Result := 2; end;
var i: Integer; s: string;
begin WriteLn(Integer.Zero, Integer.Mk(4)); Double.Q; WriteLn(TE.Cnt); i := Integer.Mk(3) + 1; WriteLn(i, i.Zero, i.Mk(9)); s := string.E; WriteLn(s, string.E); end.
