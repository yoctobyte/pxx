{ The operand is a call, a property or an `as` cast. }
{$mode delphi}
uses SysUtils;
type IShape = interface ['{0A0B0C0D-0000-0000-0000-000000000001}'] function Area: Integer; function Me: IInterface; end;
 IOth = interface ['{0A0B0C0D-0000-0000-0000-000000000002}'] end;
 TSq = class(TInterfacedObject, IShape) S: Integer; constructor Create(x: Integer); function Area: Integer; function Me: IInterface; end;
 TW = class FI: IInterface; function G: IInterface; virtual; property P: IInterface read G; property Q: IInterface read FI; end;
 TF = function: IInterface; TMk = function(n: Integer): IInterface of object;
constructor TSq.Create(x: Integer); begin S := x; end; function TSq.Area: Integer; begin Result := S * S; end; function TSq.Me: IInterface; begin Result := Self; end;
function TW.G: IInterface; begin Result := FI; end; function Mu: IInterface; begin Result := TSq.Create(9); end;
var s: IShape; w: TW; f: TF; a: array[0..1] of IInterface; r: record I: IInterface; end; q: TSq; e: IInterface;
begin
  w := TW.Create; s := TSq.Create(2); w.FI := s; a[1] := s; r.I := s; f := Mu;
  WriteLn(w.FI is IShape, w.G is IShape, w.P is IShape, w.Q is IShape, a[1] is IShape, r.I is IShape, f() is IShape, s.Me is IShape);
  WriteLn(w.FI is IOth, w.G is IOth, w.P is IOth, w.Q is IOth, a[1] is IOth, r.I is IOth, f() is IOth, s.Me is IOth);
  q := w.G as TSq; WriteLn(q.S); q := s.Me as TSq; WriteLn(q.S); WriteLn((w.P as TSq).S, (a[1] as TSq).S, (s.Me as IShape).Area);
  WriteLn(Supports(s.Me, IShape), Supports(w.P, IOth), Supports(w.G as IShape, IOth), Supports(w.G as IShape, IInterface));
  if Supports(s.Me as IShape, IInterface, e) then WriteLn('e'); e := nil;
  a[0] := nil; WriteLn(a[0] is IShape);
end.
