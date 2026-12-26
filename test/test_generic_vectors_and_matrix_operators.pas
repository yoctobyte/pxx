{ Everyday program. }
{$mode objfpc}{$H+}{$modeswitch advancedrecords}
uses SysUtils, Math, Classes;
type
  generic TVec<T> = record private type PT = ^T; private F: array of T; function GetI(i: SizeInt): T; procedure SetI(i: SizeInt; const v: T); public procedure Push(const v: T); function Len: SizeInt; property I[ix: SizeInt]: T read GetI write SetI; default; class operator +(const a, b: TVec): TVec; class operator =(const a, b: TVec): Boolean; end;
  TMat = record const N = 2; var M: array[0..N - 1, 0..N - 1] of Double; class function Ident: TMat; static; class operator *(const a, b: TMat): TMat; class operator *(const a: TMat; k: Double): TMat; class operator -(const a: TMat): TMat; class operator Explicit(const a: TMat): string; function Det: Double; end;
  TIVec = specialize TVec<Integer>; TSVec = specialize TVec<string>;
function TVec.GetI(i: SizeInt): T; begin Result := F[i]; end; procedure TVec.SetI(i: SizeInt; const v: T); begin F[i] := v; end; procedure TVec.Push(const v: T); begin SetLength(F, Length(F) + 1); F[High(F)] := v; end; function TVec.Len: SizeInt; begin Result := Length(F); end;
class operator TVec.+(const a, b: TVec): TVec; var k: SizeInt; begin Result.F := Copy(a.F, 0, Length(a.F)); for k := 0 to High(b.F) do Result.Push(b.F[k]); end;
class operator TVec.=(const a, b: TVec): Boolean; var k: SizeInt; begin Result := a.Len = b.Len; if Result then for k := 0 to a.Len - 1 do if a.F[k] <> b.F[k] then Exit(False); end;
class function TMat.Ident: TMat; var r, c: Integer; begin for r := 0 to N - 1 do for c := 0 to N - 1 do Result.M[r, c] := Ord(r = c); end;
class operator TMat.*(const a, b: TMat): TMat; var r, c, k: Integer; begin Result := Default(TMat); for r := 0 to N - 1 do for c := 0 to N - 1 do for k := 0 to N - 1 do Result.M[r, c] += a.M[r, k] * b.M[k, c]; end;
class operator TMat.*(const a: TMat; k: Double): TMat; var r, c: Integer; begin Result := a; for r := Low(Result.M) to High(Result.M) do for c := Low(Result.M[r]) to High(Result.M[r]) do Result.M[r, c] *= k; end;
class operator TMat.-(const a: TMat): TMat; begin Result := a * -1; end; class operator TMat.Explicit(const a: TMat): string; begin Result := Format('[%.1f %.1f; %.1f %.1f]', [a.M[0, 0], a.M[0, 1], a.M[1, 0], a.M[1, 1]]); end;
function TMat.Det: Double; begin Result := M[0, 0] * M[1, 1] - M[0][1] * M[1][0]; end;
function Pow(b: TMat; e: Integer): TMat; begin Result := TMat.Ident; while e > 0 do begin if Odd(e) then Result := Result * b; b := b * b; e := e shr 1; end; end;
var a, b, c: TIVec; s: TSVec; m: TMat; k: Integer; arr: array[1..2] of TSVec;
begin
  for k := 1 to 3 do a.Push(k); b := a; b.Push(9); c := a + b; c[0] := 100; WriteLn(c.Len, c[0], a[0], ' ', a = b, a = a, ' ', (a + a).Len, (a + b)[6]);
  s.Push('x'); s.Push('y'); s := s + s; s[1] := s[0] + s[3]; arr[1] := s; arr[2] := arr[1] + s; WriteLn(s.Len, s[1], arr[2].Len, arr[2][5]);
  m := TMat.Ident; m.M[0, 1] := 1; m.M[1, 0] := 1; m.M[1, 1] := 0; WriteLn(string(Pow(m, 10)), ' ', Pow(m, 10).Det:0:1, ' ', string(-(m * 2.5)), ' ', TMat.N, ' ', Pow(m, 30).M[0, 1]:0:0);
end.
