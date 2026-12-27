{ several in one list, captured }
{$mode objfpc}
type TE = (x, y, z); PTE = ^TE; PL = ^LongInt; TA = array[0..3] of Word; PA = ^TA; PPA = ^PA; PW = ^Word; PPW = ^PW; TF = (f0, f1); PF = ^TF;
procedure A(p: PL; q: PTE; n: PW); begin WriteLn(p^, ' ', q^, ' ', n^); end;
procedure B(p: PF; q: PTE; s: PPA; i: Integer; t: PPW; u: Pointer);
  procedure N; begin WriteLn(p^, q^, s^^[i], ' ', t^^); end;
begin WriteLn(p^, ' ', q^, ' ', s^^[i], ' ', t^^); N; end;
var e: TE; l: LongInt; w: Word; f: TF; a1: TA = (1, 2, 3, 4); pa1: PA; pw1: PW;
begin e := z; l := 2; w := 1; f := f1; A(@l, @e, @w); pa1 := @a1; pw1 := @w; B(@f, @e, @pa1, 2, @pw1, nil); end.
