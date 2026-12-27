{ each count }
{$mode objfpc}
type TB = class(TInterfacedObject) N: string; destructor Destroy; override; end;
TAct = interface procedure Invoke; end; TMk = interface function Invoke(k: Integer): TAct; end;
TMkC = class(TB, TMk) function Invoke(k: Integer): TAct; end; TFr = class(TB) S: TMkC; K: IInterface; end;
TIn2 = class(TB, TAct) F: TFr; I: IInterface; constructor Create(a: TFr); procedure Invoke; end;
destructor TB.Destroy; begin WriteLn('~', N, RefCount); inherited; end;
procedure TIn2.Invoke; begin WriteLn(RefCount, F.RefCount, F.S.RefCount); end; constructor TIn2.Create(a: TFr); begin N := 'in'; F := a; I := a; end;
function TMkC.Invoke(k: Integer): TAct; var c: TFr; ci: IInterface; begin c := TFr.Create; c.N := 'fr'; ci := c; c.S := Self; WriteLn(RefCount); c.K := Self; WriteLn(RefCount, c.RefCount); Result := TIn2.Create(c); WriteLn(RefCount, c.RefCount); end;
procedure W(k: Integer); var a: TAct; m: TMk; o: TMkC; begin o := TMkC.Create; o.N := 'mk'; m := o; WriteLn(o.RefCount); a := m.Invoke(1); WriteLn(o.RefCount); a.Invoke; WriteLn('x'); a := nil; WriteLn('y', o.RefCount); m := nil; end;
begin W(1); WriteLn('ok'); end.
