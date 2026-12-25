unit uunit_omitted_headers;
{$mode delphi}{$H+}
interface
type TU<X> = class V: X; function Get(k: Integer): X; procedure Put(const a: X); end;
 TP = record q: Integer; function Dbl(n: Integer): Integer; class function Mk(n: Integer): TP; static; end;
function Free1(a, b: Integer): Int64;
procedure Free2(var s: string);
procedure Ov(n: Integer); overload;
procedure Ov; overload;
implementation
function TU<X>.Get; begin WriteLn('get', k); Result := V; end;
procedure TU<X>.Put; begin V := a; end;
function TP.Dbl; begin Result := q * n; end;
class function TP.Mk; begin Result.q := n; end;
function Free1; begin Result := a * b; end;
procedure Free2; begin s := s + '+'; end;
procedure Ov; begin WriteLn('ov0'); end;
procedure Ov(n: Integer); begin WriteLn('ov', n); end;
end.
