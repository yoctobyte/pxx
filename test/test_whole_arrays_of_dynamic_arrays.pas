{ Fixed arrays of dynamic arrays: assignment, rows, value parameters, function
  results used and discarded, and the memory all of that leaves behind. }
{$mode objfpc}{$H+}
type
  TA = array of string; TW = array[0..1] of TA; TS = array[0..1] of string;
  TR = record w: TW; m: array[0..1] of TW; end; T3 = array[1..2, 0..1] of TA;
var a: array[0..1] of TW; b: array[0..1, 0..1] of array of string; peak: PtrUInt;
function MW(n: Integer): TW;
begin SetLength(Result[1], 2); Result[1][1] := StringOfChar('m', 30 + n mod 3); end;
function MS(n: Integer): TS; begin Result[1] := StringOfChar('s', 30 + n mod 3); end;
function VW(w: TW): Integer; begin w[0] := w[1]; w[1] := nil; Result := Length(w[0][1]); end;
function VS(w: TS): Integer; begin w[0] := w[1]; w[1] := Copy(w[1], 2, 9); Result := Length(w[0] + w[1]); end;
function T(n: Integer): Integer;
var x, y: TW; r, q: TR; c, d: T3; s: TS; l: TA = ('p', 'q'); k: array[0..1] of TS;
begin
  x := MW(n); y := x; x[1] := nil; Result := Length(y[1][1]) + VW(y) + VW(MW(n)) + VS(MS(n));
  if Length(y[1][1]) < 30 then Result := -1000;
  MS(n); MW(n); s := MS(n); Result := Result + VS(s) + Length(s[1]);
  r.w := y; r.m[1] := MW(n); r.m[0] := r.m[1]; q := r; r.w[1][1] := 'z'; Result := Result + Length(q.m[0][1][1]) + Length(MW(n)[1]);
  SetLength(c[2, 1], 1); c[2, 1][0] := StringOfChar('c', 40); c[1] := c[2]; d := c; c[1, 1] := nil; Result := Result + Length(d[1, 1][0]);
  k[1] := MS(n); k[0] := k[1]; k[1][1] := ''; Result := Result + Length(k[0][1]);
  Result := Result + Length(MW(n)[1][1]) + Ord(MW(n)[1, 1][3]) + Ord(MS(n)[1][2]);
  l[1] := l[0] + 'w'; Result := Result + Length(l[1]);
end;
var i, u: Integer;
begin
  WriteLn(T(0), ' ', T(1), ' ', T(2));
  SetLength(b[1][1], 2); b[1][1][0] := 'q'; WriteLn(b[1, 1, 0], b[1, 1][0], Length(b[0][1]));
  SetLength(a[1][1], 2); a[1][1][0] := 'y'; a[0] := a[1]; a[1][1][0] := 'n'; WriteLn(a[0, 1, 0], Length(a[1][1]), Length(a[0][0]));
  u := 0; peak := 0;
  for i := 1 to 3000 do begin u := T(i); if i = 500 then peak := GetFPCHeapStatus.CurrHeapUsed; end;
  WriteLn(u, ' ', GetFPCHeapStatus.CurrHeapUsed <= peak + 2000);
end.
