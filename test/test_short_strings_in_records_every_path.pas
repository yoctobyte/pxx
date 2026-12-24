{$mode objfpc}{$H+}
{ short strings in records reached every way }
type TS = string[12]; TRec = packed record N: TS; V: Integer; T: array[1..3] of TS; end; PRec = ^TRec; TArr = array of TRec;
  TObj = class R: TRec; P: PRec; A: TArr; function Get(i: Integer): TS; procedure Put(i: Integer; const s: TS); property X[i: Integer]: TS read Get write Put; default; end;
function TObj.Get(i: Integer): TS; begin Result := R.T[i]; end;
procedure TObj.Put(i: Integer; const s: TS); begin R.T[i] := s + '!'; end;
function Mk(const n: string; v: Integer): TRec; begin Result.N := n; Result.V := v; Result.T[1] := n; Result.T[2] := n + n; Result.T[3] := ''; end;
procedure Up(var s: TS); begin s := UpCase(s[1]) + Copy(s, 2, 255); end;
procedure Lst(const a: array of TS); var i: Integer; begin for i := 0 to High(a) do Write(a[i], Length(a[i]), ' '); WriteLn; end;
var o: TObj; r: TRec; p: PRec; a: TArr; i: Integer; s: string; w: array[Boolean] of TS; c: Char; x: TS;
begin
  o := TObj.Create; o.R := Mk('one', 1); o.P := @o.R; SetLength(o.A, 2); o.A[1] := Mk('two', 2);
  WriteLn(o.P^.N, o.P^.T[2], o.A[1].T[2], o.A[1].N[2], o[2]); o[3] := 'zz'; WriteLn(o[3], Length(o[3])); Up(o.P^.T[1]); Up(o.A[1].N); WriteLn(o.R.T[1], o.A[1].N);
  p := @r; r := Mk('verylongstringindeed', 7); WriteLn(p^.N, '|', p^.T[2], '|', Length(p^.T[2]), p^.V); p^.T[2][3] := '#'; WriteLn(r.T[2]); Lst(r.T); Lst(['a', 'bcd', '']);
  with p^ do begin N := 'with'; T[1] := N + T[3]; Insert('XX', T[1], 2); Delete(N, 1, 2); end; WriteLn(r.N, r.T[1]);
  a := Copy(o.A); a[1].N := 'chg'; WriteLn(o.A[1].N, a[1].N); w[False] := 'no'; w[True] := 'yes'; WriteLn(w[1 > 0], w[1 < 0]);
  s := r.T[1]; for c in s do Write(c, '.'); WriteLn; case r.N of 'th': WriteLn('th!'); 'x': WriteLn('x'); else WriteLn('other'); end;
  x := 'abc'; if (x > 'abb') and (x < 'abd') and (x <> r.N) then WriteLn('cmp'); s := x; s := s + x + 'd' + x[2]; WriteLn(s, Pos('ca', s), Pos(x, s)); i := 0; Val('123', i); Str(i: 6, x); WriteLn(x, '|'); WriteLn(x + '' = '   123');
  FillChar(x, SizeOf(x), 0); WriteLn(Length(x), SizeOf(x), SizeOf(r)); x := StringOfChar('q', 20); WriteLn(x); SetLength(x, 3); WriteLn(x); x := x + x + x + x + x; WriteLn(x, Length(x));
end.
