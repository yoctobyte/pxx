{ TPoint, Rect, Bounds }
{$mode objfpc}{$H+}
uses Classes;
const R: TRect = (Left: 1; Top: 2; Right: 5; Bottom: 8);
type PRect = ^TRect; var p: TPoint; q: TRect; pr: PRect; s: TSmallPoint;
begin p := Point(3, 4); q := Rect(1, 2, 3, 4); pr := @q; s := SmallPoint(5, 6); WriteLn(p.X, p.Y, ' ', pr^.Right, ' ', R.Right - R.Left, ' ', s.Y, ' ', Bounds(1, 1, 5, 6).Bottom, ' ', PointsEqual(p, Point(3, 4)), InvalidPoint(-1, -1), InvalidPoint(p), PointsEqual(s, s)); end.
