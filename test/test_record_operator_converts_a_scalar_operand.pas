{$mode objfpc}{$H+}{$modeswitch advancedrecords}
uses SysUtils;
type TP = record X, Y: LongInt; constructor Create(a, b: LongInt); function Sum: LongInt; class operator +(a, b: TP): TP; class operator =(a, b: TP): Boolean; class operator :=(a: LongInt): TP; class operator Explicit(a: TP): string; class function Zero: TP; static; end;
generic TBox<T> = class v: T; function Get: T; procedure Put(const a: T); end; TSB = specialize TBox<string>;
constructor TP.Create(a, b: LongInt); begin X := a; Y := b; end; function TP.Sum: LongInt; begin Result := X + Y; end; class operator TP.+(a, b: TP): TP; begin Result.X := a.X + b.X; Result.Y := a.Y + b.Y; end; class operator TP.=(a, b: TP): Boolean; begin Result := (a.X = b.X) and (a.Y = b.Y); end; class operator TP.:=(a: LongInt): TP; begin Result.X := a; Result.Y := a; end; class operator TP.Explicit(a: TP): string; begin Result := Format('(%d,%d)', [a.X, a.Y]); end; class function TP.Zero: TP; begin Result := TP.Create(0, 0); end;
function TBox.Get: T; begin Result := v; end; procedure TBox.Put(const a: T); begin v := a; end;
var p, q: TP; s: string; sb: TSB; begin p := TP.Create(1, 2); q := 7 + p; WriteLn(q.Sum, (p + 5) = 5, 5 = p); q := p + 1 + 2; WriteLn(q.X, q.Y, ansistring(q), string(p + 1) + string(q)); if q = 3 then WriteLn('eq'); s := string(TP.Zero) + 'x'; WriteLn(s); end.
