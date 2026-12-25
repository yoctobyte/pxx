{$mode objfpc}{$H+}{$modeswitch arrayoperators}
type TRow = array[0..2] of LongInt; TDR = array of TRow; TSR = array[1..2] of string; TDS = array of TSR; TW = array[0..1] of TDR; TDD = array of TDR;
type R = record e: TDR; end; C = class private fx: TDR; fs: TDS; function GetS: TDS; public property X: TDR read fx write fx; property S: TDS read GetS; end;
function C.GetS: TDS; begin Result := fs; end;
var g: TW;
function F1(n: Integer): TDR; begin SetLength(Result, n); Result[n - 1][1] := n; end;
function F2: TDR; begin Result := g[1]; end;
function F3: TDS; begin SetLength(Result, 2); Result[1][2] := 'f3'; end;
function F4: TDD; begin SetLength(Result, 1); Result[0] := F1(2); end;
function F5: TRow; begin Result := g[1][0]; end;
var o: C; x: TDR; y: TDS; z: R;
begin g[1] := F1(3); WriteLn(F2[2][1], Length(F2), F1(4)[3][1]); y := F3; WriteLn(y[1][2], F3[1][2], F3[1, 2]); WriteLn(F4[0][1][1]); g[1][0][2] := 6; WriteLn(F5[2]);
 o := C.Create; o.X := F1(2); WriteLn(o.X[1][1], Length(o.X)); o.fs := F3; WriteLn(o.S[1][2]); z.e := o.X; WriteLn(z.e[1][1]); x := z.e; WriteLn(x[1][1]); with z do WriteLn(e[1][1]); WriteLn(z.e = nil); z.e := nil; WriteLn(Length(z.e)); o.Free; end.
