program n1;
{$mode objfpc}
type IA = interface procedure P(d: Double); cdecl; end;
TA = class(TInterfacedObject, IA) procedure P(d: Double); end;
procedure TA.P(d: Double); begin WriteLn(d:0:1) end;
var i: IA; begin i := TA.Create; i.P(2.5) end.
