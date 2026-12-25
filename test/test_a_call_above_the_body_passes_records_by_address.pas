{ Forward routines and methods called above their bodies with nil, a method pointer or a record. }
{$mode objfpc}{$H+}
uses SysUtils;
type TM = procedure of object; TR = record a, b, c: Integer; end; TS = record s: string; end;
 TC = class procedure P; procedure K; procedure N(x: TM); procedure V(x: TM); virtual; class procedure CN(x: TM); procedure Rx(r: TR; s: TS; i: IInterface); constructor Create(x: TM); end;
 TD = class(TC) procedure V(x: TM); override; end;
 I1 = interface procedure N(x: TM); end;
procedure Rv(r: TR; s: TS; i: IInterface); forward;
function Mk(k: Integer): TR; begin Result.a := k; Result.b := k + 1; Result.c := k + 2; end;
var g: TR; gs: TS; o: TC;
procedure TC.P; begin WriteLn('P'); end;
constructor TC.Create(x: TM); begin if x <> nil then x(); end;
procedure TC.K; begin N(@P); N(nil); V(@P); V(nil); CN(@P); CN(nil); Rx(g, gs, nil); Rx(Mk(7), gs, nil); WriteLn(g.c, gs.s); end;
procedure TC.N(x: TM); begin if x <> nil then x() else WriteLn('nil'); end;
procedure TC.V(x: TM); begin if x <> nil then x() else WriteLn('nil'); end;
procedure TD.V(x: TM); begin if x <> nil then x() else WriteLn('dnil'); end;
class procedure TC.CN(x: TM); begin if x <> nil then x() else WriteLn('cnil'); end;
procedure TC.Rx(r: TR; s: TS; i: IInterface); begin WriteLn(r.c, s.s, i = nil); r.c := 99; s.s := 'changed'; end;
procedure Go; begin Rv(g, gs, nil); Rv(Mk(7), gs, nil); WriteLn(g.c, gs.s); end;
procedure Rv(r: TR; s: TS; i: IInterface); begin WriteLn(r.c, s.s, i = nil); r.c := 99; s.s := 'changed'; end;
begin g := Mk(1); gs.s := 'str'; o := TC.Create(nil); o.K; o := TD.Create(@o.P); o.K; Go; end.
