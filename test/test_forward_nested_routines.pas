{ mutual recursion, a parser }
{$mode objfpc}{$H+}
procedure Outer(n: Integer);
var depth: Integer; s: string;
  procedure B(k: Integer); forward;
  procedure A(k: Integer); begin s := s + 'a'; Inc(depth); if k > 0 then B(k - 1); end;
  procedure B(k: Integer); begin s := s + 'b'; if k > 0 then A(k - 1); end;
begin depth := 0; A(n); WriteLn(s, ' ', depth); s := ''; B(n); WriteLn(s, ' ', depth); end;
function IsEven(n: Integer): Boolean;
  function Odd1(k: Integer): Boolean; forward;
  function Even1(k: Integer): Boolean; begin if k = 0 then Result := True else Result := Odd1(k - 1); end;
  function Odd1(k: Integer): Boolean; begin if k = 0 then Result := False else Result := Even1(k - 1); end;
begin Result := Even1(n); end;
type TP = class FS: string; function Expr(const t: string): Integer; end;
function TP.Expr(const t: string): Integer;
var p: Integer; calls: Integer;
  function E: Integer; forward;
  procedure Skip; begin while (p <= Length(t)) and (t[p] = ' ') do Inc(p); end;
  function F: Integer;
  begin Inc(calls); Skip; if t[p] = '(' then begin Inc(p); Result := E; Skip; Inc(p); end
    else begin Result := 0; while (p <= Length(t)) and (t[p] in ['0'..'9']) do begin Result := Result * 10 + Ord(t[p]) - 48; Inc(p); end; end; FS := FS + 'f'; end;
  function T1: Integer; begin Result := F; Skip; while (p <= Length(t)) and (t[p] = '*') do begin Inc(p); Result := Result * F; Skip; end; end;
  function E: Integer; begin Result := T1; while (p <= Length(t)) and (t[p] in ['+', '-']) do begin Inc(p); if t[p - 1] = '+' then Result := Result + T1 else Result := Result - T1; end; end;
begin p := 1; calls := 0; Result := E; FS := FS + Chr(48 + calls); end;
var q: TP;
begin Outer(5); WriteLn(IsEven(10), IsEven(7)); q := TP.Create; WriteLn(q.Expr('2 * (3 + 4) - 5'), ' ', q.Expr('((1+2)*(3+4))'), ' ', q.FS); q.Free; end.
