program test_generic_class_named_as_a_used_units_class;
{$mode objfpc}{$H+}{$modeswitch advancedrecords}
uses contnrs, classes;
type
  TStack = class x: Integer; procedure Push(a: Integer); end;
  generic TQueue<T> = class F: T; procedure Push(const a: T); function Pop: T; end;
  generic TPoint<T> = record x: T; class operator +(const a, b: TPoint): TPoint; end;
  TQ = specialize TQueue<string>; TP = specialize TPoint<Integer>;
procedure TStack.Push(a: Integer); begin x := a; end;
procedure TQueue.Push(const a: T); begin F := F + a; end;
function TQueue.Pop: T; begin Result := F; end;
class operator TPoint.+(const a, b: TPoint): TPoint; begin Result.x := a.x + b.x; end;
var s: TStack; q: TQ; c: contnrs.TStack; p: TP; i: Integer;
begin
  s := TStack.Create; s.Push(4); writeln(s.x); s.Free;
  q := TQ.Create; q.Push('a'); q.Push('b'); writeln(q.Pop); q.Free;
  c := contnrs.TStack.Create; c.Push(@i); writeln(c.Pop = @i, c.Count); c.Free;
  p.x := 4; p := p + p; writeln(p.x);
end.
