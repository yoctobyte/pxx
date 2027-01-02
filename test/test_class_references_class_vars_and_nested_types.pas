program test_class_references_class_vars_and_nested_types;
{$mode delphi}
uses sysutils;
type TInner = record v: Integer; class function Make(i: Integer): TInner; static; class operator Add(a, b: TInner): TInner; class operator Implicit(i: Integer): TInner; class operator Equal(a, b: TInner): Boolean; function Twice: Integer; end; TShape = class; TShapeClass = class of TShape; TShape = class private class var FCount: Integer; public const Kind = 'shape'; Sides: Integer = 3; class function Name: string; virtual; class procedure Reg(c: TShapeClass); static; constructor Create(n: Integer = 4); virtual; class property Count: Integer read FCount write FCount; var F: TInner; end;
  TSq = class(TShape) public const Kind = 'sq'; class function Name: string; override; constructor Create(n: Integer = 9); override; end;
class function TShape.Name: string; begin Result := ClassName + Kind; end; class procedure TShape.Reg(c: TShapeClass); begin Inc(FCount, Length(c.Name)); end; constructor TShape.Create(n: Integer); begin F := n; end;
class function TInner.Make(i: Integer): TInner; begin Result.v := i; end; class operator TInner.Add(a, b: TInner): TInner; begin Result.v := a.v + b.v; end; class operator TInner.Implicit(i: Integer): TInner; begin Result.v := i * 10; end; class operator TInner.Equal(a, b: TInner): Boolean; begin Result := a.v = b.v; end; function TInner.Twice: Integer; begin Result := v * 2; end;
class function TSq.Name: string; begin Result := '[' + inherited Name + Kind + ']'; end; constructor TSq.Create(n: Integer); begin inherited Create(n + 1); end;
var c: TShapeClass; s: TShape; r: TInner; arr: array of TShapeClass;
begin
  c := TSq; s := c.Create; writeln(s.Name, s.F.v, s.Kind, TSq.Kind, TSq(s).Kind, s.Sides, TShape.Sides); TShape.Reg(c); TShape.Reg(TShape); writeln(TSq.Count, s.Count); r := 3; r := r + 4 + s.F; writeln(r.v, ' ', (r + 1).Twice, r = TInner.Make(170), TInner.Make(2).Twice);
  SetLength(arr, 2); arr[0] := TShape; arr[1] := TSq; for c in arr do with c.Create(c.Count) do begin write(F.v, Name, ClassParent.ClassName, InheritsFrom(TSq), ' '); Free; end; writeln; TSq.Count := 5; writeln(TShape.Count, s is TSq, s is TShape, s.ClassType = TSq, TShapeClass(s.ClassType).Name); TShape.Sides := 8; writeln(TSq.Sides); s.Free;
end.
