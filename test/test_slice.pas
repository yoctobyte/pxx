{ Fixed, dynamic and open arrays. }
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
  SetLength(d, 4); d[1] := 6; WriteLn(Sum(Slice(d, 2))); Open(d, 2); Open(a, 4); SetLength(ds, 3); ds[0] := 'q'; ds[2] := 'r'; for i := 1 to 3 do Show(Slice(ds, i)); dp := [p[1], p[0]]; WriteLn(PX(Slice(dp, 1)), PX(p)); WriteLn(Sum(Slice(d, 0)));
end.
