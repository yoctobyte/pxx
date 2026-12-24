{$mode objfpc}{$H+}{$modeswitch typehelpers}
type TA = array of string; H = type helper for string function Sp: TA; end;
function H.Sp: TA; begin SetLength(Result, 2); Result[0] := Self; Result[1] := 'x'; end;
var s, t: string;
begin t := 'k'; for s in t.Sp do Write(s, ';'); for s in 'qw'.Sp do Write(s, ';'); WriteLn(Length('ab'.Sp), 'ab'.Sp[1]); end.
