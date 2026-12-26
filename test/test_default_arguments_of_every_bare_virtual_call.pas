{ no parens, empty parens, class methods, interfaces }
{$mode objfpc}{$H+}
type TI = interface procedure M(a: Integer; b: string = 'ib'); end; TA = class(TInterfacedObject, TI) S: string; procedure V(X: Integer = 1; const H: string = 'h'); virtual; function F(X: Integer = 5): Integer; virtual; class procedure CV(X: Integer; Y: Integer = 8); virtual; procedure M(a: Integer; b: string = 'cb'); virtual; procedure O(X: Integer); virtual; overload; procedure O(X: Integer; Y: string; Z: Double = 1.5); virtual; overload; procedure G; class procedure CG; end;
TB = class(TA) procedure V(X: Integer = 1; const H: string = 'h'); override; procedure T; end;
procedure TA.V(X: Integer; const H: string); begin WriteLn('V', X, H); end;
function TA.F(X: Integer): Integer; begin Result := X * 2; end;
class procedure TA.CV(X: Integer; Y: Integer); begin WriteLn('CV', X, Y); end;
procedure TA.M(a: Integer; b: string); begin WriteLn('M', a, b); end;
procedure TA.O(X: Integer); begin WriteLn('O1 ', X); end;
procedure TA.O(X: Integer; Y: string; Z: Double); begin WriteLn('O2 ', X, Y, Z:0:2); end;
class procedure TA.CG; begin CV(4); CV(4, 5); end;
procedure TA.G; begin V; V(); V(2); V(3, 'x'); WriteLn(F, F(), F(1), F + F(2)); CV(1); CV(1, 2); M(6); M(7, 'y'); O(1); O(2, 'k'); O(3, 'k', 2.5); with Self do begin V(9); M(1); end; end;
procedure TB.V(X: Integer; const H: string); begin inherited V(X + 10); inherited; inherited V; end;
procedure TB.T; begin V(1); inherited F; end;
var a: TA; i: TI; begin a := TA.Create; a.G; a.CG; TB.CG; a.Free; a := TB.Create; a.G; TB(a).T; i := a; i.M(5); end.
