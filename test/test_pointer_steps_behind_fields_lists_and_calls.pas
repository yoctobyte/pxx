{ Records, doubles, PChar, untyped pointers, delphi members on a pointer sum. }
{$mode delphi}{$H+}{$POINTERMATH ON}
uses SysUtils, Generics.Collections;
type TR = record A, B: Integer; end; PR = ^TR; PPR = ^PR; TX = record P: array[0..2] of PR; Q: array of PDouble; end; TArr = array[0..2] of PR;
var rs: array[0..5] of TR; i: Integer; x: TX; px: ^TX; g: TArray<PR>; u: array[0..1] of Pointer; pc: array[0..1] of PChar; pw: array[0..1] of PWideChar; ds: array[0..5] of Double; pp: PPR; ppp: ^PPR; l: TList<PR>; ar: TArr; e: PR; w: WideString;
function F(k: Integer): TArr; begin Result[k] := @rs[k]; end;
begin for i := 0 to 5 do begin rs[i].A := i; rs[i].B := -i; ds[i] := i / 2; end; x.P[1] := @rs[1]; Inc(x.P[1]); WriteLn(x.P[1].A); x.P[1] := x.P[1] + 2; WriteLn(x.P[1]^.B); px := @x; Dec(px^.P[1], 3); WriteLn(px.P[1].A); SetLength(x.Q, 2); x.Q[1] := @ds[1]; Inc(x.Q[1], 2); WriteLn(x.Q[1]^:0:1); SetLength(g, 2); g[0] := @rs[2]; Inc(g[0]); WriteLn(g[0].A, (g[0] + 1).A, (g[0] - 1)^.A);
u[0] := @rs[0]; u[1] := u[0]; Inc(u[1], 8); WriteLn(PR(u[1]).A, ' ', PByte(u[1]) - PByte(u[0])); pc[0] := 'hello'; Inc(pc[0]); pc[1] := pc[0] + 2; WriteLn(pc[0], pc[1], pc[1] - pc[0]); e := @rs[1]; pp := @e; ppp := @pp; Inc(pp^); Inc(ppp^^); WriteLn(e.A, (pp^ + 1).A, pp^ - PR(@rs[0])); l := TList<PR>.Create; l.Add(@rs[4]); WriteLn((l[0] + 1).A, (l[0] - 4)^.A); ar := F(1); WriteLn((F(2)[2] + 1).A, (ar[1] + 1).A); for i := 0 to 1 do begin x.P[i] := @rs[i]; while x.P[i].A < 3 do Inc(x.P[i]); Write(x.P[i].B); end; WriteLn; l.Free; end.
