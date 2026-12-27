{ overloads, @, two levels }
{$mode objfpc}{$H+}
{$modeswitch nestedprocvars}
uses SysUtils;
type TArr = array[1..3] of string; TF = function(x: Integer): string is nested;
procedure Test(const a: TArr; var total: Integer; d: array of Integer);
const K = 7; Name = 'nm';
type TL = record x, y: Integer; end;
var l: TL; m: array[0..2] of string; dyn: array of Integer; f: Double;
  procedure P1(n: Integer); forward;
  function F2(n: Integer; const s: string): string; forward;
  procedure Third; var l: Integer; begin l := 5; WriteLn('third ', l, ' ', total); if total < 20 then P1(l); end;
  procedure P1(n: Integer); begin Inc(total, n * K); l.x := total; m[n mod 3] := F2(n, Name); dyn[1] := n; f := f + 0.5; if total < 100 then Third; end;
  function F2(n: Integer; const s: string): string;
    procedure Deep; begin if n > 2 then P1(n - 3); F2 := s + IntToStr(l.x) + a[2]; end;
  begin Result := 'none'; Deep; Result := Result + '!' + IntToStr(High(d)); end;
begin SetLength(dyn, 3); f := 1; l.y := 3; Third; P1(2); WriteLn(m[0], '|', m[1], '|', m[2], ' ', l.x, l.y, dyn[1], ' ', f:0:2, F2(1, 'z')); end;
procedure Ov;
var s: string;
  procedure W(i: Integer); overload; forward;
  procedure W(const t: string); overload; forward;
  procedure Both; begin W(1); W('two'); end;
  procedure W(const t: string); overload; begin s := s + '<' + t + '>'; if Length(s) < 20 then W(9); end;
  procedure W(i: Integer); overload; begin s := s + '[' + IntToStr(i) + ']'; end;
begin Both; W('x'); W(3); WriteLn(s); end;
procedure Addr;
var acc: string;
  function G(x: Integer): string; forward;
  procedure Use(f: TF); begin acc := acc + f(4); end;
  procedure H; begin Use(@G); end;
  function G(x: Integer): string; begin Result := IntToStr(x) + 'g' + IntToStr(Length(acc)); end;
begin acc := 'q'; H; Use(@G); WriteLn(acc); end;
function Nest2(n: Integer): Integer;
  function A: Integer;
    function C(k: Integer): Integer; forward;
    function B(k: Integer): Integer; begin Inc(n); if k <= 0 then Exit(n); Result := C(k - 1) + 1; end;
    function C(k: Integer): Integer; begin if k <= 0 then Exit(n * 10); Result := B(k - 1) + 2; end;
  begin Result := B(4); end;
begin Result := A + n; end;
var arr: TArr; t: Integer;
begin arr[2] := 'A2'; t := 0; Test(arr, t, [1, 2, 3]); WriteLn(t); Ov; Addr; WriteLn(Nest2(1)); end.
