{ message with a text, DispatchStr, inherited, and beside message numbers. }
{$mode objfpc}{$H+}
type
  TNum = packed record Id: LongWord; V: Integer; end;
  TStrM = packed record S: string[20]; V: Integer; end;
  TA = class procedure N1(var m: TNum); message 1; procedure Hi(var m: TStrM); message 'hi'; procedure Bye(var m: TStrM); message 'bye'; procedure N2(var m: TNum); message 2; end;
  TB = class(TA) procedure Hello(var m: TStrM); message 'hi'; procedure Bye(var m: TStrM); message 'bye'; procedure Solo(var m: TStrM); message 'solo'; end;
  TC = class(TB) end;
  TD = class procedure S(var m: TStrM); message 'only'; end;
procedure TA.N1(var m: TNum); begin WriteLn('n1 ', m.V); end; procedure TA.N2(var m: TNum); begin WriteLn('n2 ', m.V); end;
procedure TA.Hi(var m: TStrM); begin WriteLn('A.hi ', m.V); m.V := m.V + 1; end; procedure TA.Bye(var m: TStrM); begin WriteLn('A.bye ', m.V); end;
procedure TB.Hello(var m: TStrM); begin Write('B.hello/'); inherited; WriteLn(m.V); end; procedure TB.Bye(var m: TStrM); begin WriteLn('B.bye'); end;
procedure TB.Solo(var m: TStrM); begin Write('solo '); inherited; WriteLn('.'); end; procedure TD.S(var m: TStrM); begin WriteLn('D ', m.V); end;
procedure Go(o: TObject; const s: string); var m: TStrM; begin m.S := s; m.V := 10; o.DispatchStr(m); end;
procedure GoN(o: TObject; n: Integer); var m: TNum; begin m.Id := n; m.V := n * 3; o.Dispatch(m); end;
var o: TObject; i: Integer; begin
  for i := 1 to 4 do begin case i of 1: o := TA.Create; 2: o := TB.Create; 3: o := TC.Create; 4: o := TD.Create; end; WriteLn(o.ClassName); Go(o, 'hi'); Go(o, 'bye'); Go(o, 'solo'); Go(o, 'only'); Go(o, 'HI'); Go(o, ''); Go(o, 'none'); GoN(o, 0); GoN(o, 1); GoN(o, 2); GoN(o, 3); o.Free; end;
end.
