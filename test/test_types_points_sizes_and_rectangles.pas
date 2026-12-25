{ The Types unit: TPoint, TSize, TRect, TPointF, TRectF and the Rect functions. }
{$mode objfpc}{$H+}
uses Types, Classes;
procedure W(const r: TRect); begin Write('[', r.Left, ' ', r.Top, ' ', r.Right, ' ', r.Bottom, ']'); end;
procedure P(const r: TPoint); begin Write('(', r.X, ' ', r.Y, ')'); end;
procedure F(const r: TPointF); begin Write('(', r.x:0:2, ' ', r.y:0:2, ')'); end;
var a, b, c: TRect; q: TPoint; s: TSize; sp: TSmallPoint; k: TSplitRectType; f1, f2: TPointF; rf, rg: TRectF; d: TIntegerDynArray;
begin
  a := Rect(1, 2, 11, 22); b := TRect.Create(Point(5, 6), 20, 30); W(a); W(b); W(a * b); W(a + b); WriteLn(a = b, a <> b, a.IntersectsWith(b), a.Contains(b), a.Contains(Rect(2, 3, 4, 5)), a.Contains(Point(11, 3)), PtInRect(a, Point(1, 2)));
  c := a; c.Intersect(b); W(c); c.Union(Rect(-3, 0, 1, 1)); W(c); WriteLn(IntersectRect(c, a, Rect(50, 50, 60, 60)), c.IsEmpty, UnionRect(c, a, a), EqualRect(c, a)); W(c); W(TRect.Empty); W(TRect.Union([Point(3, 9), Point(-1, 4), Point(7, 5)])); WriteLn;
  c.Offset(2, 3); W(c); c.Offset(Point(-1, -1)); W(c); c.SetLocation(10, 10); W(c); c.Location := Point(0, 5); W(c); c.Inflate(1, 2); W(c); c.Inflate(1, 2, 3, 4); W(c); c.Width := 50; c.Height := 60; W(c); c.Size := Size(7, 8); W(c); P(c.CenterPoint); P(CenterPoint(Rect(5, 5, -2, 0))); P(c.TopLeft); P(c.BottomRight); WriteLn(c.Vector[2], c.Size.cx, Size(c).cy);
  for k := srLeft to srBottom do begin W(a.SplitRect(k, 4)); W(a.SplitRect(k, 0.25)); end; WriteLn; c := TRect.Create(Point(9, 9), Point(1, 2), True); W(c); W(TRect.Create(Rect(4, 4, 1, 1), True)); W(TRect.Create(Point(3, 3))); OffsetRect(c, 1, 1); InflateRect(c, -1, 0); W(c); W(Bounds(1, 1, 5, 6)); WriteLn(IsRectEmpty(c));
  q := TPoint.Create(3, 4); P(q + Point(1, 1)); P(q - Point(1, 1)); WriteLn(q.Distance(TPoint.Zero):0:2, q = Point(3, 4), q <> Point(3, 4), TPoint.PointInCircle(q, Point(0, 0), 5), TPoint.PointInCircle(q, Point(0, 0), 4), q.Add(q).X, q.Subtract(q).IsZero); sp := TSmallPoint(q); q := sp; P(q); q.Offset(1, 1); q.SetLocation(q); P(q); WriteLn;
  s := TSize.Create(3, 4); s := s + Size(1, 1) - Size(0, 2); WriteLn(s.cx, s.cy, s = Size(4, 3), s <> Size(4, 3), s.Distance(Size(0, 0)):0:2, s.IsZero, s.Width, SizeOf(TRect), SizeOf(TPoint), SizeOf(TPointF), SizeOf(TRectF));
  f1 := TPointF.Create(1.5, -2.5); f2 := TPointF.Create(Point(2, 3)); F(f1 + f2); F(f1 - f2); F(-f1); F(f1 * 2); F(2 * f1); WriteLn((f1 * f2):0:2, f1 = f2, f1 <> f2, f1.Length:0:3, f1.Distance(f2):0:3, f1.DotProduct(f2):0:2, f1.IsZero); P(f1.Ceiling); P(f1.Floor); P(f1.Truncate); P(f1.Round); F(f1.Scale(3)); F(f1.Add(Point(1, 1))); f1.Offset(1, 1); f1.Offset(f2); F(f1); f1.SetLocation(4, 5); F(f1.Subtract(Point(1, 1))); WriteLn;
  rf.Left := 1; rf.Top := 2; rf.Width := 3; rf.Height := 4; rg := rf; rg.Offset(0.5, -5); rg := rg.Union(rf); WriteLn(rg.Left:0:2, rg.Top:0:2, rf.TopLeft.x:0:1); SetLength(d, 3); WriteLn(Length(d));
end.
