{ as a routine }
{$mode delphi}
uses SysUtils;
type TCmp = function(const a, b: string): Integer; TA = class class function Cmp(const a, b: string): Integer; static; end;
class function TA.Cmp(const a, b: string): Integer; begin Result := 5; end;
procedure O(c: TCmp); begin WriteLn(c('a', 'b')); end;
var c: TCmp; begin c := TA.Cmp; O(c); O(TA.Cmp); end.
