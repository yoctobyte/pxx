{ procedural variables: every kind of result }
{$mode objfpc}{$H+}
{ procedural types in records/arrays/classes, all kinds of results }
uses SysUtils, Variants;
type
  TR = record a, b: Integer; end; TBig = record x: array[0..5] of Integer; end;
  TFI = function(a: Int64; b: Byte): Int64; TFS = function(const s: string; n: Integer): string; TFR = function(n: Integer): TR; TFB = function(n: Integer): TBig; TFD = function(a: Double; b: Integer; c: Single): Double; TFSS = function(n: Integer): ShortString; TFSet = function(n: Integer): TSysCharSet; TFV = function(n: Integer): Variant; TFA = function(n: Integer): TBytes; TFC = function(n: Integer): Currency;
  TTab = record name: string; d: TFD; s: TFS; r: TFR; end;
function FI(a: Int64; b: Byte): Int64; begin Result := a shl b; if b > 40 then a := 0; end;
function FS(const s: string; n: Integer): string; begin Result := s + IntToStr(n); if n > 3 then Result := Result + '!'; end;
function FR(n: Integer): TR; begin Result.a := n; Result.b := -n; end;
function FB(n: Integer): TBig; var i: Integer; begin for i := 0 to 5 do Result.x[i] := n * i; end;
function FD(a: Double; b: Integer; c: Single): Double; begin Result := a / b + c; if Result > 100 then a := 0; end;
function FSS(n: Integer): ShortString; begin Str(n, Result); Result := '<' + Result + '>'; end;
function FSet(n: Integer): TSysCharSet; begin Result := ['a', Chr(98 + n)]; end;
function FV(n: Integer): Variant; begin if n > 1 then Result := 'v' + IntToStr(n) else Result := 2.5; end;
function FA(n: Integer): TBytes; begin SetLength(Result, n); Result[n - 1] := n; end;
function FC(n: Integer): Currency; begin Result := n / 4; if n = 3 then n := 0; end;
const Tab: array[0..1] of TTab = ((name: 'one'; d: @FD; s: @FS; r: @FR), (name: 'two'; d: nil; s: @FS; r: nil));
var i: Integer; big: TFB; ss: TFSS; st: TFSet; v: TFV; a: TFA; fi1: TFI; c: TFC; arr: array[1..2] of TFD; d: Double; ds: array of TFS;
begin
  for i := 0 to 1 do with Tab[i] do begin Write(name, ' ', s('x', i * 4)); if Assigned(d) then Write(' ', d(10, 4, 0.25): 0: 3, ' ', r(7).b, ' ', d(d(8, 2, 1), 5, d(1, 1, 1)): 0: 3); WriteLn; end;
  big := @FB; WriteLn(big(3).x[5], ' ', big(2).x[big(1).x[2]]); ss := @FSS; WriteLn(ss(42), Length(ss(-1))); st := @FSet; WriteLn('a' in st(1), 'c' in st(1), 'd' in st(1)); v := @FV; WriteLn(v(1), ' ', v(2)); a := @FA; WriteLn(Length(a(5)), a(3)[2]);
  fi1 := @FI; WriteLn(fi1(3, 41), ' ', fi1(fi1(1, 2), 3)); c := @FC; WriteLn(c(3): 0: 2, ' ', c(5) * 2: 0: 2); arr[1] := @FD; arr[2] := arr[1]; d := arr[1](1, 2, 3) - arr[2](3, 2, 1) * arr[1](1, 1, 1); WriteLn(d: 0: 3); SetLength(ds, 2); ds[1] := @FS; WriteLn(ds[1](ds[1]('p', 1), 2));
end.
