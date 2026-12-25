{ `o.G()(3)` for every kind of receiver. }
{$mode objfpc}{$H+}{$modeswitch advancedrecords}
type TF = function(k: Integer): Integer; TA = array of TF; TC = class function G: TF; function A: TA; property P: TF read G; class function CG: TF; static; end; TR = record function G(j: Integer): TF; end; I1 = interface function G: TF; end; TI = class(TInterfacedObject, I1) function G: TF; end;
function D(k: Integer): Integer; begin Result := k * 2; end;
function TC.G: TF; begin Result := @D; end; class function TC.CG: TF; begin Result := @D; end; function TC.A: TA; begin SetLength(Result, 2); Result[1] := @D; end; function TR.G(j: Integer): TF; begin Result := @D; end; function TI.G: TF; begin Result := @D; end;
var o: TC; r: TR; i: I1; begin o := TC.Create; i := TI.Create;
WriteLn(o.G()(3)); 
WriteLn(TC.CG()(4)); 
WriteLn(r.G(1)(5));
WriteLn(i.G()(6)); WriteLn(o.A()[1](7));
end.
