{ Interface, abstract, record and pointed-to routines with a by-value method pointer or interface. }
{$mode objfpc}{$H+}{$modeswitch advancedrecords}
uses SysUtils;
type TM = procedure of object;
 I1 = interface ['{11111111-2222-3333-4444-555555555555}'] procedure N(x: TM); procedure W(i: IInterface; s: string); end;
 TA = class(TInterfacedObject, I1) procedure N(x: TM); procedure W(i: IInterface; s: string); procedure P; procedure Ab(x: TM); virtual; abstract; end;
 TB = class(TA) procedure Ab(x: TM); override; end;
 TR = record k: Integer; procedure N(x: TM); class procedure S(x: TM); static; end;
 TF = procedure(x: TM); TFO = procedure(x: TM) of object;
var a: TA; i: I1; r: TR; f: TF; fo: TFO;
procedure Go; forward;
procedure Free1(x: TM); begin if x <> nil then x() else WriteLn('fnil'); end;
procedure TA.P; begin WriteLn('P'); end;
procedure TA.N(x: TM); begin if x <> nil then x() else WriteLn('nil'); end;
procedure TA.W(i: IInterface; s: string); begin WriteLn(i = nil, s); i := Self; end;
procedure Go; begin a := TB.Create; i := a; i.N(@a.P); i.N(nil); i.W(nil, 's'); i.W(i, 't'); a.Ab(@a.P); a.Ab(nil); r.N(@a.P); r.N(nil); TR.S(@a.P); TR.S(nil);
 f := @Free1; f(@a.P); f(nil); fo := @a.N; fo(@a.P); fo(nil); i := nil; end;
procedure TB.Ab(x: TM); begin if x <> nil then x() else WriteLn('abnil'); end;
procedure TR.N(x: TM); begin if x <> nil then x() else WriteLn('rnil'); end;
class procedure TR.S(x: TM); begin if x <> nil then x() else WriteLn('snil'); end;
begin Go; end.
