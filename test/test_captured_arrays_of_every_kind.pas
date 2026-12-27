{ open, dynamic, fixed }
{$mode objfpc}{$H+}
uses SysUtils;
type TR = record n: string; v: Integer; end; TD = array of Integer; TK = array[0..1] of Integer;
function Sum(const a: array of Integer): Integer; var i: Integer; begin Result := 0; for i := Low(a) to High(a) do Result := Result + a[i]; end;
procedure T1(const r: array of TR; s: array of string; b: array of Byte; const v: array of const);
  procedure Show; var i: Integer; begin for i := 0 to High(r) do Write(r[i].n, r[i].v, ' '); for i := 0 to High(s) do begin s[i] := s[i] + '!'; Write(s[i], ' '); end; WriteLn(Length(b), b[High(b)], ' ', High(v), ' ', v[1].VInteger); end;
  procedure Two; procedure Three; var e: Integer; begin for e in b do Write(e, ','); WriteLn(Format('%s-%d', v)); end; begin Three; end;
begin Show; Two; WriteLn(s[0]); end;
procedure T2(a: array of Integer; m: TD; k: TK; var o: array of Integer);
  procedure Go(d: Integer); begin WriteLn(Sum(a), ' ', Sum(m), ' ', High(k), ' ', High(m), ' ', Low(a)); a[0] := a[0] + 1; m[0] := 9; k[1] := 5; o[High(o)] := d; if d > 0 then Go(d - 1); end;
  function Total: Integer; begin Result := Sum(a) + Sum(o) + Length(a); end;
begin Go(2); WriteLn(a[0], k[1], ' ', Total); end;
{$R+}
procedure T3(a: array of Integer);
  function Get(i: Integer): Integer; begin Result := a[i]; end;
begin WriteLn(Get(1)); try WriteLn(Get(7)); except on e: ERangeError do WriteLn('range'); end; end;
{$R-}
type TC = class F: Integer; procedure M(const a: array of string); end;
procedure TC.M(const a: array of string); procedure In1; begin F := F + High(a); WriteLn(a[F]); end; begin In1; end;
var r: array[0..1] of TR; d: TD; k: TK = (1, 2); o: array[3..5] of Integer = (1, 1, 1); c: TC;
begin r[0].n := 'x'; r[1].n := 'y'; r[1].v := 4; T1(r, ['p', 'q'], [1, 2, 250], ['fmt', 42]); SetLength(d, 2); d[1] := 3; T2([10, 20], d, k, o); WriteLn(d[0], k[1], o[5]); T3([4, 5]); c := TC.Create; c.M(['a', 'b']); c.Free; end.
