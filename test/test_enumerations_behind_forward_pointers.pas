{ fields, packed ones, results }
{$mode objfpc}
type PTE = ^TE; TE = (x, y, z); PS = ^TS; TS = 1..3; PB = ^LongBool; {$packenum 1} PK = ^TK; TK = (k0, k1); PC = ^Char;
  TR = record p: PTE; k: PK; q: ^TE; end; PPT = ^PTE;
  TA = array[0..2] of TE; PA = ^TA;
function F: PTE; const v: TE = z; begin F := @v; end;
procedure Lst(p: PTE; n: Integer); var i: Integer; begin for i := 0 to n - 1 do Write(p[i], ' '); WriteLn; end;
var e: TE; kk: TK; r: TR; b: LongBool; lb: PB; s: string; ppp: PPT; pt: PTE; aa: TA = (z, y, x); xa: PA; q: ^TE; ks: array[0..1] of TK = (k1, k0); d: array of PTE;
begin e := y; r.p := @e; r.q := @e; kk := k1; r.k := @kk; WriteLn(r.p^, r.k^); b := True; lb := @b; WriteLn(lb^); Str(r.p^, s); WriteLn(s);
 pt := @e; ppp := @pt; WriteLn(ppp^^); q := @e; WriteLn(q^, Succ(q^), Ord(q^)); Lst(@aa[0], 3); Lst(aa, 3); WriteLn(PTE(@e)^); r.k := @ks; WriteLn(r.k[1]); SetLength(d, 1); d[0] := @e;
 case q^ of y: WriteLn('case'); end; if q^ = r.p^ then WriteLn('eq'); q^ := x; WriteLn(e); with r do WriteLn(p^); end.
