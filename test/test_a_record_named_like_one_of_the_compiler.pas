{ a copy takes its strings }
{$mode objfpc}{$H+}
type TTokenKind = (ka, kb); TToken = record Kind: TTokenKind; SVal: AnsiString; IVal: Int64; Line: Integer; end;
var Cur: TToken;
function Get(c: Char; n: Integer): AnsiString; var i: Integer; begin SetLength(Result, n); for i := 1 to n do Result[i] := c; end;
procedure F; var sv: TToken; a, b, c: AnsiString; begin sv := Cur; Cur.SVal := Get('n', 5); a := Get('a', 5); b := Get('b', 5); c := Get('c', 5); Cur := sv; WriteLn(Cur.SVal, ' ', a, b, c); end;
begin Cur.SVal := Get('k', 5); F; F; WriteLn(Cur.SVal); end.
