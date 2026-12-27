{ an object is no routine }
{$mode delphi}
type TF = function(constref a: Integer): Integer; TR = interface function Invoke(const a: Integer): Integer; end;
TX = class(TInterfacedObject, TR) function Invoke(const a: Integer): Integer; end;
TC = class class procedure K(const x: TF); overload; class procedure K(const x: TR); overload; procedure L(const x: TF); overload; procedure L(const x: TR); overload; end;
function TX.Invoke(const a: Integer): Integer; begin Result := a; end;
class procedure TC.K(const x: TF); begin WriteLn(1); end; class procedure TC.K(const x: TR); begin WriteLn(2); end; procedure TC.L(const x: TF); begin WriteLn(1); end; procedure TC.L(const x: TR); begin WriteLn(2); end;
function G: TX; begin Result := TX.Create; end;
var c: TC; x: TX;
begin TC.K(TX.Create); c := TC.Create; c.L(TX.Create); x := G; c.L(x); TC.K(x); c.L(G); end.
