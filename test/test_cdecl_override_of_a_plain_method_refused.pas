program n3;
{$mode objfpc}
type TA = class procedure P(d: Double); virtual; end;
TB = class(TA) procedure P(d: Double); override; cdecl; end;
procedure TA.P(d: Double); begin end;
procedure TB.P(d: Double); cdecl; begin WriteLn(d:0:1) end;
var i: TA; begin i := TB.Create; i.P(2.5) end.
