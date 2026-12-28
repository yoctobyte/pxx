{ operator := from a string takes a Char and a string argument }
{$mode objfpc}{$H+}
type
  IM = interface function GetName: string; end;
  TC = class(TInterfacedObject, IM) FName: string; constructor Create(const A: string); function GetName: string; end;
  TBox = class procedure Put(const V: IM); function P2(const V: IM): TBox; end;
constructor TC.Create(const A: string); begin FName := A; end;
function TC.GetName: string; begin Result := FName; end;
operator :=(const A: string): IM; begin Result := TC.Create(A); end;
procedure TBox.Put(const V: IM); begin WriteLn(V.GetName); end;
function TBox.P2(const V: IM): TBox; begin WriteLn(V.GetName); Result := Self; end;
procedure Q(const V: IM); begin WriteLn(V.GetName); end;
var b: TBox; i: IM; s: string;
begin
  i := 'abc'; WriteLn(i.GetName); s := 'xy'; i := s; WriteLn(i.GetName);
  Q('one'); Q(s); b := TBox.Create; b.Put('4'); b.Put('four'); b.Put(s); b.P2('5').P2('six').Put('z'); b.Free;
end.
