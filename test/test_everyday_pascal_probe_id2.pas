{ Found by a batch of everyday programs. }
{$mode objfpc}{$H+}
type V = record K: Integer; N: Double; end; operator := (d: Double): V; begin Result.K := 1; Result.N := d; end; operator := (b: Boolean): V; begin Result.K := 2; Result.N := Ord(b); end; var a, b: V; i: Integer; x, y: Double; function F: V; begin Result := Double(i mod 3); end; begin i := 5; WriteLn(F.K, F.N:0:2); end.
