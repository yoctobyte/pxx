{ for i in TRange.Create(3, 6) }
{$mode objfpc}{$modeswitch advancedrecords}
type TEn = record C, E: Integer; function MoveNext: Boolean; property Current: Integer read C; end; TRange = record A, B: Integer; constructor Create(x, y: Integer); function GetEnumerator: TEn; class function Mk(x, y: Integer): TRange; static; end;
TCR = class A: Integer; constructor Create(x: Integer); function GetEnumerator: TEn; destructor Destroy; override; end;
constructor TRange.Create(x, y: Integer); begin A := x; B := y; end; function TRange.GetEnumerator: TEn; begin Result.C := A - 1; Result.E := B; end; class function TRange.Mk(x, y: Integer): TRange; begin Result.A := x; Result.B := y; end;
constructor TCR.Create(x: Integer); begin A := x; end; function TCR.GetEnumerator: TEn; begin Result.C := 0; Result.E := A; end; destructor TCR.Destroy; begin Write('~'); end;
function TEn.MoveNext: Boolean; begin Inc(C); Result := C <= E; end; function F: TRange; begin Result := TRange.Create(1, 2); end;
var i: Integer; r: TRange; begin for i in TRange.Mk(1, 3) do Write(i); for i in F do Write(i); r := TRange.Create(3, 6); for i in r do Write(i); for i in TCR.Create(3) do Write(i); WriteLn; for i in TRange.Create(3, 6) do Write(i); end.
