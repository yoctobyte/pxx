{ message N methods, Dispatch, DefaultHandler and their inherited forms. }
program m1;
{$mode objfpc}{$H+}
const WM_A = 100; WM_B = WM_A + 1;
type
 TMsg = record Id: Cardinal; P: Integer; end;
 TA = class procedure HA(var m: TMsg); message WM_A; procedure HB(var m: TMsg); message WM_B; end;
 TB = class(TA) procedure HA(var m: TMsg); message WM_A; procedure Other(var m: TMsg); message WM_B; procedure New(var m: TMsg); message 7; procedure DefaultHandler(var m); override; end;
 TC = class(TB) message: string; procedure HB(var m: TMsg); message $70000001; procedure DefaultHandler(var m); override; procedure Go(id: Cardinal); end;
 TD = class procedure Dispatch(var m); override; procedure X(var m: TMsg); message 3; end;
 TE = class(TD) procedure Dispatch(var m); override; end;
 TP = class end;
procedure TA.HA(var m: TMsg); begin WriteLn('A.HA ', m.P); m.P := m.P + 1; end;
procedure TA.HB(var m: TMsg); begin WriteLn('A.HB ', m.P); inherited; end;
procedure TB.HA(var m: TMsg); begin WriteLn('B.HA'); inherited; end;
procedure TB.Other(var m: TMsg); begin WriteLn('B.Other'); inherited; end;
procedure TB.New(var m: TMsg); begin WriteLn('B.New'); inherited; end;
procedure TB.DefaultHandler(var m); begin WriteLn('B.def ', TMsg(m).Id); inherited DefaultHandler(m); end;
procedure TC.HB(var m: TMsg); begin WriteLn('C.HB'); inherited; end;
procedure TC.DefaultHandler(var m); begin WriteLn('C.def ', TMsg(m).P); inherited; end;
procedure TC.Go(id: Cardinal); var m: TMsg; begin m.Id := id; m.P := 50; Dispatch(m); Self.Dispatch(m); DefaultHandler(m); end;
procedure TD.Dispatch(var m); begin WriteLn('D.disp'); inherited Dispatch(m); end;
procedure TD.X(var m: TMsg); begin WriteLn('D.X'); end;
procedure TE.Dispatch(var m); begin WriteLn('E.disp'); inherited; end;
var o: TObject; m: TMsg; ids: array[0..5] of Cardinal = (100, 101, 7, 3, 5, $70000001); i, k: Integer; d: TD;
begin
 for k := 0 to 5 do
 begin
  case k of 0: o := TA.Create; 1: o := TB.Create; 2: o := TC.Create; 3: o := TD.Create; 4: o := TE.Create; else o := TP.Create; end;
  for i := 0 to 5 do begin WriteLn('-- ', o.ClassName, ' ', ids[i]); m.Id := ids[i]; m.P := i; o.Dispatch(m); WriteLn(m.P); end;
  o.DefaultHandler(m);
  if o is TC then TC(o).Go(7);
  o.Free;
 end;
 d := TE.Create; m.Id := 3; d.Dispatch(m); d.Free;
end.
