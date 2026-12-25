{ v * 2 with operator * (TVec; Single). }
{$mode objfpc}{$modeswitch advancedrecords}
type TF = record x, y: Single; class operator * (const a, b: TF): Single; class operator * (const a: TF; f: Single): TF; class operator * (f: Single; const a: TF): TF; end;
class operator TF.* (const a, b: TF): Single; begin Result := a.x * b.x; end;
class operator TF.* (const a: TF; f: Single): TF; begin Result.x := a.x * f; Result.y := 0; end;
class operator TF.* (f: Single; const a: TF): TF; begin Result.x := a.x * f; Result.y := 1; end;
procedure F(const r: TF); begin WriteLn(r.x:0:1, r.y:0:1); end;
var a: TF; i: Integer; d: Double;
begin a.x := 3; a.y := 4; WriteLn((a * a):0:1); F(a * 1.5); F(1.5 * a); i := 2; d := 2; F(a * d); F(a * 2); F(a * i); F(2 * a); F(i * a); end.
