{ F(2)[2] + 1. }
{$mode delphi}{$H+}{$POINTERMATH ON}
type TRR = record A: Integer; end; PR = ^TRR; TArr = array[0..2] of PR; TC = class A: Integer; end; TArC = array[0..2] of TC; TArS = array[0..2] of string; var rs: array[0..5] of TRR; p: PR;
function F(k: Integer): TArr; begin Result[k] := @rs[k]; end; function G: TArr; begin Result[1] := @rs[4]; end;
begin rs[3].A := 33; rs[1].A := 11; p := F(2)[2]; WriteLn(p = @rs[2]); p := F(2)[2] + 1; WriteLn(p^.A); WriteLn(F(1)[1]^.A); Inc(p, G[1] - F(2)[2]); WriteLn(p = @rs[5]); if G[1] = @rs[4] then WriteLn('y'); end.
