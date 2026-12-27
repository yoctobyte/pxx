{ methods with set of Char, set of Byte, array of string }
{$mode objfpc}{$H+}
type TCh = set of Char; TB = set of Byte;
 TC = class function S(const c: TCh): Integer; overload; function S(const c: array of string): Integer; overload; function B(const c: TB): Integer; overload; function B(const c: array of string): Integer; overload; end;
function TC.S(const c: TCh): Integer; begin Result := 1; end;
function TC.S(const c: array of string): Integer; begin Result := 2; end;
function TC.B(const c: TB): Integer; begin Result := 1; end;
function TC.B(const c: array of string): Integer; begin Result := 2; end;
function U(const c: array of string): Integer; begin Result := 2; end;
function U(const c: TCh): Integer; begin Result := 1; end;
var o: TC;
begin o := TC.Create; WriteLn(o.S(['x']), o.S(['x', 'y']), o.B([7]), U(['a'])); o.Free; end.
