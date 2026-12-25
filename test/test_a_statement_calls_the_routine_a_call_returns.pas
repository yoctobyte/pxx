{ `F()(3);` and `o.M()();`: the second list calls the returned routine. }
{$mode objfpc}{$H+}
type TM = procedure of object; TMA = procedure(k: Integer) of object; TP = procedure; TPA = procedure(k: Integer); TC = class procedure P; procedure Q(k: Integer); function GM: TM; function GA(j: Integer): TMA; end;
var o: TC;
procedure TC.P; begin WriteLn('P'); end; procedure TC.Q(k: Integer); begin WriteLn('Q', k); end;
function TC.GM: TM; begin Result := @P; end; function TC.GA(j: Integer): TMA; begin Result := @Q; end;
procedure G1; begin WriteLn('G1'); end; procedure G2(k: Integer); begin WriteLn('G2', k); end;
function F1: TM; begin Exit(@o.P); end; function F2: TMA; begin Exit(@o.Q); end; function F3: TP; begin Exit(@G1); end; function F4(k: Integer): TPA; begin Exit(@G2); end;
var m: TM;
begin o := TC.Create; if GetHeapStatus.TotalAllocated = 0 then WriteLn(SizeOf(THeapStatus)); F1()(); F2()(3); F3()(); F4(1)(4); o.GM()(); o.GA(1)(5); m := F1(); m(); end.
