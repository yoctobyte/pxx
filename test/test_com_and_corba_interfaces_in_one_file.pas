{ The interfaces directive counts from where it stands. }
{$mode objfpc}{$H+}
type
  IA = interface ['{00000000-0000-0000-0000-0000000000A2}'] procedure Q; end;
  {$interfaces corba}
  IC = interface procedure Q; end;
  {$interfaces com}
  IB = interface ['{00000000-0000-0000-0000-0000000000A3}'] procedure Q; end;
  TA = class(TInterfacedObject, IA, IB) procedure Q; destructor Destroy; override; end;
  TC = class(TObject, IC) procedure Q; destructor Destroy; override; end;
procedure TA.Q; begin WriteLn('q'); end;
destructor TA.Destroy; begin WriteLn('gone A'); inherited; end;
procedure TC.Q; begin WriteLn('qc'); end;
destructor TC.Destroy; begin WriteLn('gone C'); inherited; end;
procedure Run; var a: IA; b: IB; c: IC; begin a := TA.Create; a.Q; a := nil; b := TA.Create; b.Q; b := nil; c := TC.Create; c.Q; c := nil; end;
begin Run; WriteLn('end'); end.
