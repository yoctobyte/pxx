{ fields, a routine and a variable named like ones of System }
{$mode objfpc}
uses SysUtils, Variants;
type TF = record CP_UTF8, VarInteger: Integer; end;
procedure ReadBarrier; begin writeln('mine'); end;
var f: TF; IsConsole: Integer; v: Variant;
begin f.CP_UTF8 := 1; f.VarInteger := 2; IsConsole := 3; ReadBarrier; writeln(f.CP_UTF8 + f.varinteger + IsConsole); v := 'x'; writeln(VarType(v) = varString); end.
