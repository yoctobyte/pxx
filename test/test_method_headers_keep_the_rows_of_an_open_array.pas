{ Calls before the body, abstract, interface, record and procedural-type headers. }
{$mode objfpc}{$H+}{$modeswitch advancedrecords}
type TF = array[1..2] of string[7]; TS = array[0..1] of string; TI = array[0..2] of Integer; TA = array of Integer;
 IX = interface procedure XI(const v: array of TI); procedure XS(const v: array of TS); procedure XA(const v: array of TA); end;
 TB = class(TInterfacedObject, IX)
   procedure F(const v: array of TF); procedure S(const v: array of TS); procedure I(const v: array of TI); procedure A(const v: array of TA);
   procedure VI(const v: array of TI); virtual; abstract; procedure VS(const v: array of TS); virtual; abstract; procedure VA(k: Integer; const v: array of TA); virtual; abstract;
   class procedure CS(const v: array of TS); static; class procedure CI(const v: array of TI); static;
   procedure XI(const v: array of TI); procedure XS(const v: array of TS); procedure XA(const v: array of TA);
   procedure Go; end;
 TD = class(TB) procedure VI(const v: array of TI); override; procedure VS(const v: array of TS); override; procedure VA(k: Integer; const v: array of TA); override; end;
 TR = record x: Integer; procedure S(const v: array of TS); procedure I(const v: array of TI); procedure A(const v: array of TA); end;
 PI1 = procedure(const v: array of TI); PS1 = procedure(k: Integer; const v: array of TS); PA1 = procedure(const v: array of TA); PM = procedure(const v: array of TS) of object;
var gs: array[0..1] of TS; gi: array[0..1] of TI; gd: array[0..1] of TA; gf: array[0..1] of TF;
procedure TB.Go; var r: TR; begin F(gf); F([gf[1]]); S(gs); S([gs[1], gs[1], gs[1]]); I(gi); A(gd); VI(gi); VS(gs); VA(3, gd); CS(gs); CI(gi); S(gs[1..1]); r.S(gs); r.I(gi); r.A(gd); end;
procedure TB.F(const v: array of TF); begin WriteLn('F', High(v), v[High(v)][2]); end;
procedure TB.S(const v: array of TS); begin WriteLn('S', High(v), v[High(v)][1]); end;
procedure TB.I(const v: array of TI); begin WriteLn('I', High(v), v[High(v)][2]); end;
procedure TB.A(const v: array of TA); begin WriteLn('A', High(v), v[High(v)][1]); end;
class procedure TB.CS(const v: array of TS); begin WriteLn('CS', High(v), v[High(v)][1]); end;
class procedure TB.CI(const v: array of TI); begin WriteLn('CI', High(v), v[High(v)][2]); end;
procedure TB.XI(const v: array of TI); begin WriteLn('XI', High(v), v[High(v)][2]); end;
procedure TB.XS(const v: array of TS); begin WriteLn('XS', High(v), v[High(v)][1]); end;
procedure TB.XA(const v: array of TA); begin WriteLn('XA', High(v), v[High(v)][1]); end;
procedure TD.VI(const v: array of TI); begin WriteLn('VI', High(v), v[High(v)][2]); end;
procedure TD.VS(const v: array of TS); begin WriteLn('VS', High(v), v[High(v)][1]); end;
procedure TD.VA(k: Integer; const v: array of TA); begin WriteLn('VA', k, High(v), v[High(v)][1]); end;
procedure TR.S(const v: array of TS); begin WriteLn('RS', High(v), v[High(v)][1]); end;
procedure TR.I(const v: array of TI); begin WriteLn('RI', High(v), v[High(v)][2]); end;
procedure TR.A(const v: array of TA); begin WriteLn('RA', High(v), v[High(v)][1]); end;
procedure FI(const v: array of TI); begin WriteLn('FI', High(v), v[High(v)][2]); end;
procedure FS(k: Integer; const v: array of TS); begin WriteLn('FS', k, High(v), v[High(v)][1]); end;
procedure FA(const v: array of TA); begin WriteLn('FA', High(v), v[High(v)][1]); end;
var o: TB; x: IX; p1: PI1; p2: PS1; p3: PA1; m: PM; q: procedure(const v: array of TI);
begin gf[1][2] := 'ff'; gs[1][1] := 'ss'; gi[1][2] := 5; SetLength(gd[1], 2); gd[1][1] := 8;
  o := TD.Create; x := o; o.Go; x.XI(gi); x.XS(gs); x.XA(gd); x.XI([gi[1]]); x.XS([gs[1]]);
  p1 := @FI; p1(gi); p1([gi[1]]); p2 := @FS; p2(4, gs); p2(4, [gs[1]]); p3 := @FA; p3(gd); p3([gd[1]]); m := @o.S; m(gs); q := @FI; q(gi); end.
