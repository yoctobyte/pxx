{ arrays, records, strings and subranges of a routine }
{$mode objfpc}{$H+}
type PG = ^TG; TG = array[0..3] of Word; PR = ^TR; TR = record A: Integer; end;
procedure P;
type PF = ^TF; TF = array[1..3, 0..1] of Word; PL = ^TL; TL = array of string; PQ = ^TQ; TQ = record N: PQ; V: Integer; end; PS = ^TS; TS = string[5]; PE = ^TE; TE = 2..9;
var f: TF; q: PF; l: TL; m: PL; r: TQ; s: TS; t: PS; e: TE; u: PE;
begin f[2, 1] := 7; q := @f; WriteLn(q^[2, 1]); SetLength(l, 2); l[1] := 'x'; m := @l; WriteLn(m^[1], Length(m^)); r.V := 4; r.N := @r; WriteLn(r.N^.N^.V); s := 'abc'; t := @s; WriteLn(t^, Length(t^)); e := 5; u := @e; Inc(u^); WriteLn(e); end;
var g: TG; h: PG;
begin P; h := @g; h^[1] := 3; WriteLn(g[1]); end.
