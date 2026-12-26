{ Fixed, dynamic and two-dimensional results, functions and methods. }
{$mode delphi}{$H+}{$POINTERMATH ON}
type TR = record A: Integer; N: ^TR; end; PR = ^TR; TD = array of PR; TS = array[1..2] of PChar; TM = array[0..1, 0..1] of PR; TI = array of ^Integer; TC = class G: array[0..1] of TR; function D: TD; function S: TS; function M: TM; end; var r: array[0..5] of TR; c: TC; i: Integer; p: PR; t: PChar;
function TC.D: TD; begin SetLength(Result, 3); Result[1] := @r[1]; Result[2] := @r[2]; end; function TC.S: TS; begin Result[1] := 'one'; Result[2] := 'two'; end; function TC.M: TM; begin Result[0, 1] := @r[3]; Result[1, 0] := @r[4]; end;
function D: TD; begin Result := c.D; end; function S: TS; begin Result := c.S; end; function M: TM; begin Result := c.M; end;
begin c := TC.Create; for i := 0 to 5 do begin r[i].A := i * 10; r[i].N := @r[(i + 1) mod 6]; end; p := D[1]; WriteLn(p = @r[1], D[1].A, D[2]^.A, (D[1] + 2)^.A, D[1].N.A, D[2]^.N^.N^.A); p := c.D[2]; WriteLn(p = @r[2], c.D[1].A, c.D[2]^.A, (c.D[1] + 2)^.A);
t := S[2]; WriteLn(t, S[1], S[1][1], S[2]^, c.S[2], c.S[1][2]); p := M[0, 1]; WriteLn(p.A, M[1, 0].A, M[1][0]^.A, c.M[0, 1].A, c.M[1][0]^.A); D[1].A := 7; M[0, 1]^.A := 8; c.D[2].A := 9; Inc(c.M[1, 0]^.A); WriteLn(r[1].A, r[3].A, r[2].A, r[4].A); if (D[1] <> nil) and (D[0] = nil) then WriteLn('nil'); WriteLn(Length(D), High(S)); end.
