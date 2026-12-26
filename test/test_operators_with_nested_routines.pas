{ An operator with a nested routine ahead of another operator. }
{$mode objfpc}{$H+}
uses SysUtils;
type TF = record N, D: Int64; end;
operator * (const a, b: TF) z: TF; var k: Int64; function G(x, y: Int64): Int64; function H(q: Int64): Int64; begin H := q * k; end; begin if y = 0 then G := Abs(x) else G := G(y, x mod y); if H(1) = 0 then G := 1; end; begin k := 1; z.N := a.N * b.N; z.D := a.D * b.D; k := G(z.N, z.D); z.N := z.N div k; z.D := z.D div k; end;
operator := (n: Integer): TF; function Two(m: Integer): Integer; begin Two := m; end; begin Result.N := Two(n); Result.D := 1; end;
operator + (const a, b: TF): TF; procedure S; begin Result.N := a.N * b.D + b.N * a.D; end; begin S; Result.D := a.D * b.D; end;
operator = (const a, b: TF): Boolean; begin Result := a.N * b.D = b.N * a.D; end;
function Show(const f: TF): string; function J(const s: string): string; begin J := s + '/' + IntToStr(f.D); end; begin Show := J(IntToStr(f.N)); end;
var f, g: TF;
begin f := 6; g.N := 5; g.D := 9; WriteLn(Show(f * g)); WriteLn(Show(f + g), ' ', f = g); end.
