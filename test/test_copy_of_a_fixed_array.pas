{ An extension: fpc has Copy of dynamic arrays only. }
{$mode delphi}{$H+}
uses SysUtils;
type TP = record X, Y: Integer; S: string; end; TR = record F: array[0..3] of Integer; G: array[2..4] of string; end;
function Sum(const a: array of Integer): Integer; var i: Integer; begin Result := 0; for i := 0 to High(a) do Inc(Result, a[i]); end;
procedure Show(const a: array of string); var s: string; begin for s in a do Write(s, ' '); WriteLn(Length(a)); end;
procedure Open(const a: array of Integer; n: Integer); begin WriteLn(Sum(Slice(a, n))); end;
function PX(const a: array of TP): string; var i: Integer; begin Result := ''; for i := Low(a) to High(a) do Result := Result + a[i].S + IntToStr(a[i].Y); end;
var a: array[1..5] of Integer; d: array of Integer; s: array[0..3] of string; r: TR; i, n: Integer; p: array[0..2] of TP; ds: array of string; dp: array of TP; b: array[0..9] of Byte; db: array of Byte;
begin
  for i := 1 to 5 do a[i] := i * i; for i := 0 to 3 do begin s[i] := 's' + IntToStr(i); r.F[i] := i + 7; end; r.G[2] := 'g2'; r.G[4] := 'g' + IntToStr(4); for i := 0 to 2 do begin p[i].Y := i; p[i].S := 'p' + IntToStr(i); end;
  n := 3; WriteLn(Sum(Slice(a, n)), ' ', Sum(Slice(a, 1)), ' ', Sum(Slice(r.F, n - 1))); Show(Slice(s, n)); Show(Slice(r.G, 1)); WriteLn(PX(Slice(p, 2)));
  d := Copy(a, 1, n); WriteLn(Length(d), ' ', d[0], ' ', d[2], ' ', Sum(Slice(d, 2))); Open(d, 2); Open(a, 4);
  ds := Copy(s, 1, 2); ds[0] := 'new'; Show(ds); Show(s); ds := Copy(r.G, 2, 5); Show(ds); dp := Copy(p, 1, 2); dp[0].S := 'zz'; WriteLn(PX(dp), PX(p));
  for i := 0 to 9 do b[i] := i; db := Copy(b, 4, 3); WriteLn(db[0], db[2], Length(db)); for i := 1 to 3 do begin ds := Copy(s, i, i); Write(Length(ds), ' '); end; WriteLn(Length(Copy(s)));
end.
