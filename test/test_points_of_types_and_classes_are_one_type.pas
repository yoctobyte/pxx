{ uses in one order }
{$mode objfpc}{$H+}
uses Types, SysUtils, Classes;
type TB = class function Hit(const p: TPoint; const r: Types.TRect): Boolean; virtual; end;
function TB.Hit(const p: TPoint; const r: Types.TRect): Boolean; begin Result := PtInRect(r, p); end;
var p: Types.TPoint; q: TRect; s: string; b: TB;
begin b := TB.Create; p := Point(3, 4); q := Rect(1, 2, 13, 14); WriteLn(b.Hit(p, q), b.Hit(Point(50, 1), Rect(0, 0, 2, 2)), b.Hit(Types.Point(1, 1), Bounds(0, 0, 2, 2))); GetDir(0, s); WriteLn(s = GetCurrentDir); p.Offset(1, 1); WriteLn(p.X, q.Width); b.Free; end.
