{ (p + n)^[i], At(p, i)^, rows of short strings, in $H-. }
program td1;
{$mode objfpc}{$H-}
type S5 = string[5]; PS5 = ^S5; PSh = ^ShortString; TRec = record A: S5; B: Byte; C: array[0..1] of S5; end; PRec = ^TRec; TArr = array[1..3] of S5; PArr = ^TArr; PPS5 = ^PS5;
function At(p: PS5; i: Integer): PS5; begin At := p + i; end;
procedure Up(var s: S5); begin s := s + '!'; end;
var a: TArr; p, q: PS5; r: array[0..2] of TRec; pr: PRec; pa: PArr; i: Integer; h: array[0..1] of ShortString; ph: PSh; pp: PPS5; s: string;
begin
  for i := 1 to 3 do a[i] := 'e' + Chr(48 + i); p := @a[1];
  WriteLn((p + 1)^, Length((p + 2)^), (p + 1)^[2], p[2], p[2][1]);
  (p + 1)^ := 'toolong'; WriteLn(a[2], a[3]); (p + 2)^[1] := 'X'; WriteLn(a[3]); Up((p + 1)^); Up(p^); WriteLn(a[1], a[2]);
  Inc(p); WriteLn(p^, p - PS5(@a[1])); Dec(p); s := (p + 1)^ + '/' + At(p, 2)^; WriteLn(s); q := p; while q <> p + 3 do begin Write(q^, ','); Inc(q); end; WriteLn;
  for i := 0 to 2 do with r[i] do begin A := 'r' + Chr(48 + i); B := i; C[0] := A + 'x'; C[1] := A + 'y'; end; pr := @r[0]; WriteLn((pr + 1)^.A, (pr + 1)^.C[1], pr[2].C[0], (pr + 2)^.B, (pr + 1)^.A[2]); Inc(pr); WriteLn(pr^.A, pr[-1].A, (pr - 1)^.C[1][3]); p := @pr^.C[0]; WriteLn((p + 1)^);
  pa := @a; WriteLn(pa^[2], pa^[3][1], Length(pa^[1])); pp := @p; WriteLn(pp^^, pp^[1], (pp^ + 1)^); h[0] := 'zero'; h[1] := 'one'; ph := @h[0]; WriteLn((ph + 1)^, ph[1], SizeOf(ph^), SizeOf((ph + 1)^)); if (ph + 1)^ = 'one' then WriteLn('eq'); case (ph + 1)^ of 'one': WriteLn('case'); end; Move((ph + 1)^, s, 4); WriteLn(s, Pos('n', (ph + 1)^), Copy((ph + 1)^, 2, 2), UpCase((ph + 1)^[1]));
end.
