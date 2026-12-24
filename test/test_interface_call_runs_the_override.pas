{$mode objfpc}{$H+}
{ an interface call runs the descendant's override, whatever class lists the interface }
uses SysUtils;
type IA = interface ['{11111111-2222-3333-4444-555555555501}'] procedure P; function Q(n: LongInt): string; end;
 IB = interface(IA) ['{11111111-2222-3333-4444-555555555502}'] procedure R; end;
 TA = class(TInterfacedObject, IB, IA) procedure P; virtual; abstract; function Q(n: LongInt): string; virtual; procedure R; destructor Destroy; override; end;
 TB = class(TA) procedure P; override; procedure R; end;   { R is not virtual: IB.R stays TA's }
 TC = class(TB) function Q(n: LongInt): string; override; end;
 TD = class(TC) end;
 TE = class(TD) procedure P; override; end;
 TF = class(TE, IA) procedure P; override; end;
function TA.Q(n: LongInt): string; begin Result := 'TA.Q' + IntToStr(n); end; procedure TA.R; begin WriteLn('TA.R'); end; destructor TA.Destroy; begin WriteLn('bye ', ClassName); inherited; end;
procedure TB.P; begin WriteLn('TB.P'); end; procedure TB.R; begin WriteLn('TB.R'); end;
function TC.Q(n: LongInt): string; begin Result := 'TC.Q/' + inherited Q(n + 1); end; procedure TE.P; begin inherited P; WriteLn('TE.P'); end; procedure TF.P; begin WriteLn('TF.P'); end;
procedure Use(const a: IA; b: IB); begin a.P; WriteLn(a.Q(1)); b.P; b.R; WriteLn(b.Q(2)); end;
procedure Go(o: TA); var a: IA; b: IB; begin a := o; b := o; Use(a, b); WriteLn(Supports(a, IB), (a as IB).Q(3), o.GetInterface(IA, a)); a.P; end;
begin Go(TB.Create); Go(TC.Create); Go(TD.Create); Go(TE.Create); Go(TF.Create); end.
