{ released once }
{$mode objfpc}
type IA = interface procedure Go; end; TB = class(TInterfacedObject, IA) procedure Go; destructor Destroy; override; end;
IM = interface function Get(k: Integer): IA; end; TM = class(TInterfacedObject, IM) function Get(k: Integer): IA; end;
destructor TB.Destroy; begin WriteLn('~B'); inherited; end; procedure TB.Go; begin WriteLn('go ', RefCount); end;
function TM.Get(k: Integer): IA; var c: TB; ci: IInterface; begin c := TB.Create; ci := c; Result := TB.Create; end;
procedure W; var a: IA; m: IM; begin m := TM.Create; a := m.Get(1); a.Go; a := nil; WriteLn('y'); end;
begin W; WriteLn('ok'); end.
