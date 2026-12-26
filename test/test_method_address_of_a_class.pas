{ TB.MethodAddress and MethodName, bare in a method, through ClassType. }
{$mode delphi}
type {$M+} TA = class procedure Priv; published X: TObject; procedure DoX; procedure DoY; virtual; end; {$M-} TB = class(TA) published procedure DoY; override; procedure DoZ; end;
procedure TA.Priv; begin end; procedure TA.DoX; begin WriteLn('x'); end; procedure TA.DoY; begin WriteLn('y'); end; procedure TB.DoY; begin WriteLn('yb'); end; procedure TB.DoZ; begin WriteLn('z'); end;
type TP = procedure of object;
var b: TB; m: TMethod;
begin b := TB.Create; m.Data := b;
m.Code := b.MethodAddress('dox'); TP(m)();
m.Code := TB.MethodAddress('DoY'); TP(m)();
m.Code := b.ClassType.MethodAddress('DoZ'); TP(m)();
WriteLn(b.MethodName(b.MethodAddress('doz')), b.MethodAddress('Priv') = nil, '[', b.MethodName(nil), ']');

end.
